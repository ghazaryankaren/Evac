#include "Interaction/EvacGameplayAbility_Interact.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionMoveToForce.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Evac.h"
#include "EvacGameplayTags.h"
#include "Interaction/EvacAbilityTask_WalkTo.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionComponent.h"
#include "Interaction/EvacInteractionDefinition.h"

UEvacGameplayAbility_Interact::UEvacGameplayAbility_Interact()
{
	SetAssetTags(FGameplayTagContainer(UE::Evac::GameplayTags::Ability_Interact));
	ActivationOwnedTags.AddTag(UE::Evac::GameplayTags::State_Interacting);
	// No pickups or doors in the middle of a swing or a throw.
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Attacking);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Throwing);
	AddEventTrigger(UE::Evac::GameplayTags::Event_Interact);
}

UEvacInteractableComponent* UEvacGameplayAbility_Interact::GetThing(const FGameplayEventData* EventData)
{
	const UObject* Object = EventData != nullptr ? EventData->OptionalObject.Get() : nullptr;
	return const_cast<UEvacInteractableComponent*>(Cast<UEvacInteractableComponent>(Object));
}

bool UEvacGameplayAbility_Interact::IsAllowed(const bool bServer) const
{
	const AEvacSurvivorCharacter* Character = GetEvacSurvivorFromActorInfo();
	if (bServer)
	{
		return Target->CanBeUsedBy(Character);
	}
	return Target->IsAvailableTo(Character) && Target->IsInRange(Character);
}

void UEvacGameplayAbility_Interact::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AEvacSurvivorCharacter* Character = GetEvacSurvivor(ActorInfo);
	Target = GetThing(TriggerEventData);
	bUseStarted = false;
	bCompleted = false;
	bHoldDone = false;
	HoldMontageTask = nullptr;
	SetCanBeCanceled(/*bCanBeCanceled=*/true);

	const bool bReady = IsValid(Character) && IsValid(Target) && IsValid(Target->GetDefinition());
	if (!CommitOrCancel(bReady, Handle, ActorInfo, ActivationInfo))
	{
		return;
	}
	const bool bServer = HasAuthority(&ActivationInfo);
	if (!IsAllowed(bServer))
	{
		if (bServer)
		{
			UE_LOG(LogEvac, Log, TEXT("%s: the server refuses to let %s use it"), *GetNameSafe(Target->GetOwner()), *Character->GetName());
		}
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}

	const UEvacInteractionDefinition* Definition = Target->GetDefinition();
	if (Definition->HasUseSpot())
	{
		// The other survivor may be standing on the spot or on the way to it.
		Character->GetEvacMovement()->SetPassesTeammates(this, /*bPasses=*/true);
	}
	FVector SpotLocation;
	float SpotYaw = 0.f;
	const bool bWalks = Definition->bWalkToUseSpot && Target->TryGetUseSpot(Character, SpotLocation, SpotYaw);
	// Mark the target as busy from now on, so that no one else starts on it. A press without a walk does that itself, see
	// DoPress.
	if (bServer && (bWalks || Definition->IsHold()))
	{
		bUseStarted = true;
		Target->BeginUse(Character);
	}
	if (bWalks)
	{
		BeginWalk(SpotLocation, SpotYaw);
	}
	else if (Definition->IsHold())
	{
		BeginHold(/*bMoveToSpot=*/true);
	}
	else
	{
		DoPress();
	}
}

void UEvacGameplayAbility_Interact::BeginWalk(const FVector& SpotLocation, const float SpotYaw)
{
	if (!Target->GetDefinition()->IsHold())
	{
		SetWalkingToPress(/*bWalking=*/true);
	}
	// How long until the walk gives up, not counting the way around corners, s.
	constexpr float LongestWalk = 2.f;
	UEvacAbilityTask_WalkTo* Walk = UEvacAbilityTask_WalkTo::WalkTo(this, SpotLocation, SpotYaw, LongestWalk);
	Walk->GoRound(Target->GetWayRound(GetEvacSurvivorFromActorInfo()));
	Walk->OnDone.AddDynamic(this, &UEvacGameplayAbility_Interact::OnWalkDone);
	Walk->ReadyForActivation();
}

void UEvacGameplayAbility_Interact::OnWalkDone(bool bArrived)
{
	const AEvacSurvivorCharacter* Character = GetEvacSurvivorFromActorInfo();
	if (!IsValid(Target) || !IsValid(Character) || !IsValid(Target->GetDefinition()))
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}
	const bool bServer = HasAuthority(&CurrentActivationInfo);
	// The character got stuck on the way, but the target is within reach, so use it from here. A door must always open.
	const bool bFromHere = !bArrived
		&& !Character->IsDead()
		&& Target->CanBeUsedFromHere(Character)
		&& IsAllowed(bServer);
	if (!bArrived && !bFromHere)
	{
		// The server's decision ends it on both machines, because the owner alone may only think that the character is stuck.
		if (bServer)
		{
			EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		}
		return;
	}
	// Face the target from here on. The owner waits a moment for the server and would otherwise turn back toward the camera.
	FVector SpotLocation;
	float SpotYaw = 0.f;
	if (Target->TryGetUseSpot(Character, SpotLocation, SpotYaw))
	{
		SetFacing(SpotYaw);
	}
	if (Target->GetDefinition()->IsHold())
	{
		BeginHold(/*bMoveToSpot=*/false);
	}
	else if (bServer)
	{
		// The owner waits for the server: ending the ability here would end the server's walk, which is a moment behind.
		DoPress();
	}
}

void UEvacGameplayAbility_Interact::SetWalkingToPress(const bool bWalking)
{
	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponentFromActorInfo();
	if (!IsValid(AbilitySystem) || bWalkingToPress == bWalking)
	{
		return;
	}
	bWalkingToPress = bWalking;
	SetCanBeCanceled(!bWalking);
	if (bWalking)
	{
		AbilitySystem->AddLooseGameplayTag(UE::Evac::GameplayTags::State_FinishingInteraction);
	}
	else
	{
		AbilitySystem->RemoveLooseGameplayTag(UE::Evac::GameplayTags::State_FinishingInteraction);
	}
}

void UEvacGameplayAbility_Interact::DoPress()
{
	// Without a finish montage the interaction completes at once. With one, for a pickup, the finish ability completes it when
	// the hand reaches the target, which stays busy until then.
	if (HasAuthority(&CurrentActivationInfo))
	{
		AEvacSurvivorCharacter* Character = GetEvacSurvivorFromActorInfo();
		bCompleted = true;
		if (!bUseStarted && IsValid(Target->GetDefinition()->GetFinishMontageFor(Character)))
		{
			Target->BeginUse(Character);
		}
		if (!StartFinish())
		{
			Target->CompleteUse(Character);
		}
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}

void UEvacGameplayAbility_Interact::BeginHold(const bool bMoveToSpot)
{
	AEvacSurvivorCharacter* Character = GetEvacSurvivorFromActorInfo();
	const UEvacInteractionDefinition* Definition = Target->GetDefinition();
	// Lower limit for the rest of the hold, s, because the progress is divided by it.
	constexpr float ShortestHold = 0.05f;
	const float ShareLeft = 1.f - Target->GetHoldShareDone();
	const float HoldTime = FMath::Max(ShortestHold, Target->GetHoldTimeFor(Character) * ShareLeft);
	if (Character->IsLocallyControlled())
	{
		Character->GetInteraction()->BeginHoldProgress(HoldTime, Target->GetHoldShareDone());
	}
	if (HasAuthority(&CurrentActivationInfo))
	{
		Target->NoteHoldRunning();
	}

	// Step up to the target and face it. Root motion sources are part of movement prediction: the client moves at once, and the
	// server agrees a moment later on where the move ended.
	FVector SpotLocation;
	float SpotYaw = 0.f;
	if (Target->TryGetUseSpot(Character, SpotLocation, SpotYaw))
	{
		SetFacing(SpotYaw);
	}
	if (const TOptional<FVector> Travel = Target->BeginHoldTravel(Character); Travel.IsSet())
	{
		// The target rolls away, and the character walks after it for the length of the hold.
		UAbilityTask_ApplyRootMotionMoveToForce* Walk = UAbilityTask_ApplyRootMotionMoveToForce::ApplyRootMotionMoveToForce(
			this, TEXT("PushWalk"), Character->GetActorLocation() + Travel.GetValue(), HoldTime, /*bSetNewMovementMode=*/false,
			MOVE_Walking, /*bRestrictSpeedToExpected=*/true, /*PathOffsetCurve=*/nullptr, ERootMotionFinishVelocityMode::SetVelocity,
			FVector::ZeroVector, 0.f);
		Walk->ReadyForActivation();
	}
	else if (bMoveToSpot && Definition->HasUseSpot())
	{
		UAbilityTask_ApplyRootMotionMoveToForce* MoveTask = UAbilityTask_ApplyRootMotionMoveToForce::ApplyRootMotionMoveToForce(
			this, NAME_None, SpotLocation, Definition->MoveToUseSpotTime, /*bSetNewMovementMode=*/false, MOVE_Walking,
			/*bRestrictSpeedToExpected=*/false, /*PathOffsetCurve=*/nullptr, ERootMotionFinishVelocityMode::SetVelocity,
			FVector::ZeroVector, 0.f);
		MoveTask->ReadyForActivation();
	}

	if (Target->ShouldPlayHoldMontage(Character))
	{
		HoldMontageTask = MakeMontageTask(Definition->HoldMontage, /*Rate=*/1.f, /*bStopWhenAbilityEnds=*/true);
		HoldMontageTask->OnCompleted.AddDynamic(this, &UEvacGameplayAbility_Interact::OnHoldMontageEnded);
		HoldMontageTask->OnBlendOut.AddDynamic(this, &UEvacGameplayAbility_Interact::OnHoldMontageEnded);
		HoldMontageTask->OnInterrupted.AddDynamic(this, &UEvacGameplayAbility_Interact::OnHoldMontageEnded);
		HoldMontageTask->OnCancelled.AddDynamic(this, &UEvacGameplayAbility_Interact::OnHoldMontageEnded);
		HoldMontageTask->ReadyForActivation();
	}

	UAbilityTask_WaitDelay* HoldTask = UAbilityTask_WaitDelay::WaitDelay(this, HoldTime);
	HoldTask->OnFinish.AddDynamic(this, &UEvacGameplayAbility_Interact::OnHoldFinished);
	HoldTask->ReadyForActivation();
}

void UEvacGameplayAbility_Interact::OnHoldFinished()
{
	AEvacSurvivorCharacter* Character = GetEvacSurvivorFromActorInfo();
	// A hold that ends at a notify of its montage, timed by each machine on its own. From here on the button has no effect,
	// because releasing it just before the server's timer must not cancel the hold. The prompt disappears, and the character
	// stays in place.
	const UEvacInteractionDefinition* Definition = IsValid(Target) ? Target->GetDefinition() : nullptr;
	const bool bEndsAtNotify = IsValid(Definition) && Definition->ShouldHoldEndAtNotify();
	const bool bMontagePlaysOn = bEndsAtNotify && IsValid(HoldMontageTask) && HoldMontageTask->IsActive();
	if (bMontagePlaysOn && !bHoldDone)
	{
		bHoldDone = true;
		SetCanBeCanceled(/*bCanBeCanceled=*/false);
		if (UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponentFromActorInfo())
		{
			AbilitySystem->AddLooseGameplayTag(UE::Evac::GameplayTags::State_FinishingInteraction);
		}
		if (IsValid(Character) && Character->IsLocallyControlled())
		{
			Character->GetInteraction()->CompleteHoldProgress();
		}
	}

	// The server's timer starts later than the client's by the travel time of the activation. If the client ended the ability by
	// its own timer, it would end the server's hold early, and the server would treat it as canceled.
	if (!HasAuthority(&CurrentActivationInfo))
	{
		return;
	}

	const bool bStillAllowed = IsValid(Target) && IsValid(Character) && Target->CanBeUsedBy(Character);
	if (bStillAllowed)
	{
		// Either done now, or the finish ability will complete it at its impact. Both count as completed here, so that the end of
		// this ability does not cancel the use.
		bCompleted = true;
		if (!StartFinish())
		{
			Target->CompleteUse(Character);
		}
		if (bMontagePlaysOn)
		{
			// Done. The ability ends when the montage has played out, see OnHoldMontageEnded.
			return;
		}
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true,
		/*bWasCancelled=*/!bStillAllowed);
}

void UEvacGameplayAbility_Interact::OnHoldMontageEnded()
{
	if (bHoldDone && IsActive())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
	}
}

bool UEvacGameplayAbility_Interact::StartFinish()
{
	const AEvacSurvivorCharacter* Character = GetEvacSurvivorFromActorInfo();
	if (!IsValid(Target->GetDefinition()->GetFinishMontageFor(Character)))
	{
		return false;
	}
	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponentFromActorInfo();
	if (!IsValid(AbilitySystem))
	{
		return false;
	}

	// Start it while this ability is still active, so that the owning client receives the finish before the end of the hold and
	// keeps facing the target in between.
	FGameplayEventData Payload;
	Payload.EventTag = UE::Evac::GameplayTags::Event_InteractFinish;
	Payload.Instigator = Character;
	Payload.Target = Character;
	Payload.OptionalObject = Target;
	return AbilitySystem->HandleGameplayEvent(UE::Evac::GameplayTags::Event_InteractFinish, &Payload) > 0;
}

void UEvacGameplayAbility_Interact::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled)
{
	AEvacSurvivorCharacter* Character = GetEvacSurvivor(ActorInfo);
	SetWalkingToPress(/*bWalking=*/false);
	if (bUseStarted && !bCompleted && IsValid(Target) && IsValid(Character))
	{
		Target->CancelUse(Character);
	}
	if (IsValid(Target) && IsValid(Character))
	{
		Target->EndHoldTravel(Character);
	}
	if (IsValid(Character) && Character->IsLocallyControlled())
	{
		Character->GetInteraction()->EndHoldProgress();
	}
	if (IsValid(Character))
	{
		Character->GetEvacMovement()->SetPassesTeammates(this, /*bPasses=*/false);
	}
	if (bHoldDone)
	{
		if (UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponentFromActorInfo())
		{
			AbilitySystem->RemoveLooseGameplayTag(UE::Evac::GameplayTags::State_FinishingInteraction);
		}
		SetCanBeCanceled(/*bCanBeCanceled=*/true);
	}

	bUseStarted = false;
	bCompleted = false;
	bHoldDone = false;
	HoldMontageTask = nullptr;
	Target = nullptr;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
