#include "Interaction/EvacGameplayAbility_InteractFinish.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionMoveToForce.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Animation/AnimMontage.h"
#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Evac.h"
#include "EvacGameplayTags.h"
#include "Interaction/EvacAbilityTask_WalkTo.h"
#include "Interaction/EvacGameplayAbility_Interact.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionDefinition.h"
#include "MotionWarpingComponent.h"

const FName UEvacGameplayAbility_InteractFinish::UseSpotWarpTarget(TEXT("UseSpot"));

UEvacGameplayAbility_InteractFinish::UEvacGameplayAbility_InteractFinish()
{
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;
	// Only the server's interaction ability starts it, after its own checks. A client that could request it would choose the
	// target itself.
	NetSecurityPolicy = EGameplayAbilityNetSecurityPolicy::ServerOnlyExecution;

	SetAssetTags(FGameplayTagContainer(UE::Evac::GameplayTags::Ability_InteractFinish));
	ActivationOwnedTags.AddTag(UE::Evac::GameplayTags::State_FinishingInteraction);
	// Starts even for a user who has just gone down, or the target would stay busy.
	ActivationBlockedTags.RemoveTag(UE::Evac::GameplayTags::State_Dead);
	ActivationBlockedTags.RemoveTag(UE::Evac::GameplayTags::State_GettingUp);
	AddEventTrigger(UE::Evac::GameplayTags::Event_InteractFinish);
}

void UEvacGameplayAbility_InteractFinish::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	AEvacSurvivorCharacter* Character = GetEvacSurvivor(ActorInfo);
	Target = UEvacGameplayAbility_Interact::GetThing(TriggerEventData);
	bImpactDone = false;
	// The interaction ability marks the target busy for its user before it starts this one. For anyone else, the target is
	// neither used nor freed here.
	if (HasAuthority(&ActivationInfo) && IsValid(Target) && Target->GetCurrentUser() != Character)
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: %s may not finish using it"), *GetNameSafe(Target->GetOwner()), *GetNameSafe(Character));
		Target = nullptr;
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}

	const UEvacInteractionDefinition* Definition = IsValid(Target) ? Target->GetDefinition() : nullptr;
	const bool bCanPlay = IsValid(Character) && IsValid(Definition) && IsValid(Definition->FinishMontage);
	// If it cannot start, EndAbility completes the interaction on the server, so the target does not stay busy.
	if (!CommitOrCancel(bCanPlay, Handle, ActorInfo, ActivationInfo))
	{
		return;
	}

	// Face the way the use spot faces, where a hold or a walk has already led, or for a pickup simply toward the target.
	FVector SpotLocation;
	float FaceYaw = 0.f;
	const FVector ToThing = (Target->GetComponentLocation() - Character->GetActorLocation()).GetSafeNormal2D();
	const bool bHasSpot = Definition->IsHold() || Definition->bWalkToUseSpot;
	const bool bAtSpot = bHasSpot && Target->TryGetUseSpot(Character, SpotLocation, FaceYaw);
	if (bAtSpot)
	{
		WarpToSpot(SpotLocation, FaceYaw);
	}
	else
	{
		FaceYaw = ToThing.Rotation().Yaw;
	}
	if (Definition->HasUseSpot())
	{
		// A kick steps through the doorway, and the other survivor standing there must not block it.
		Character->GetEvacMovement()->SetPassesTeammates(this, /*bPasses=*/true);
	}
	if (!bAtSpot && !Definition->IsHold() && Definition->HasUseSpot() && !ToThing.IsNearlyZero())
	{
		StepToReach(ToThing);
	}
	SetFacing(FaceYaw);
	PlayFinish(Definition);

	if (HasAuthority(&ActivationInfo))
	{
		UAbilityTask_WaitDelay* ImpactTask = UAbilityTask_WaitDelay::WaitDelay(this, Definition->FinishImpactTime);
		ImpactTask->OnFinish.AddDynamic(this, &UEvacGameplayAbility_InteractFinish::OnImpact);
		ImpactTask->ReadyForActivation();
	}
	if (Definition->FinishEndTime > 0.f)
	{
		UAbilityTask_WaitDelay* EndTask = UAbilityTask_WaitDelay::WaitDelay(this, Definition->FinishEndTime);
		EndTask->OnFinish.AddDynamic(this, &UEvacGameplayAbility_InteractFinish::OnFinishEndTime);
		EndTask->ReadyForActivation();
	}
}

void UEvacGameplayAbility_InteractFinish::WarpToSpot(const FVector& SpotLocation, const float SpotYaw)
{
	const AEvacSurvivorCharacter* Character = GetEvacSurvivorFromActorInfo();
	UMotionWarpingComponent* Warping = Character->GetMotionWarping();
	if (!IsValid(Warping))
	{
		return;
	}
	// A character who got stuck on the way does it from where they stand, see UEvacGameplayAbility_Interact::OnWalkDone. From
	// farther than this the warp would drag them to the spot, cm. Without a warp target the montage plays unchanged.
	constexpr float WarpReach = UEvacAbilityTask_WalkTo::NearEnough + 20.f;
	if (FVector::Dist2D(SpotLocation, Character->GetActorLocation()) > WarpReach)
	{
		Warping->RemoveWarpTarget(UseSpotWarpTarget);
		return;
	}
	// The montage's warping window covers the last centimeters and degrees, so that the foot meets the door. The warp target is
	// at the feet.
	const FVector Feet = SpotLocation - FVector(0.f, 0.f, Character->GetSimpleCollisionHalfHeight());
	Warping->AddOrUpdateWarpTargetFromLocationAndRotation(UseSpotWarpTarget, Feet, FRotator(0.f, SpotYaw, 0.f));
}

void UEvacGameplayAbility_InteractFinish::StepToReach(const FVector& ToThing)
{
	// For a pickup with a use distance: without the step the hand would miss the target. Root motion sources are part of movement
	// prediction: the client steps at once, and the server agrees a moment later.
	const UEvacInteractionDefinition* Definition = Target->GetDefinition();
	FVector Spot = Target->GetComponentLocation() - ToThing * Definition->UseSpotDistance;
	Spot.Z = GetEvacSurvivorFromActorInfo()->GetActorLocation().Z;
	UAbilityTask_ApplyRootMotionMoveToForce* MoveTask = UAbilityTask_ApplyRootMotionMoveToForce::ApplyRootMotionMoveToForce(
		this, NAME_None, Spot, Definition->MoveToUseSpotTime, /*bSetNewMovementMode=*/false, MOVE_Walking,
		/*bRestrictSpeedToExpected=*/false, /*PathOffsetCurve=*/nullptr, ERootMotionFinishVelocityMode::SetVelocity,
		FVector::ZeroVector, 0.f);
	MoveTask->ReadyForActivation();
}

void UEvacGameplayAbility_InteractFinish::PlayFinish(const UEvacInteractionDefinition* Definition)
{
	if (!IsValid(Definition))
	{
		return;
	}
	// The montage does not stop with the ability: the server ends the ability earlier than the owning client would, and the
	// client's kick still has to play to the end.
	UAbilityTask_PlayMontageAndWait* MontageTask = MakeMontageTask(Definition->FinishMontage, /*Rate=*/1.f,
		/*bStopWhenAbilityEnds=*/false);
	MontageTask->OnBlendOut.AddDynamic(this, &UEvacGameplayAbility_InteractFinish::OnMontageEnded);
	MontageTask->OnInterrupted.AddDynamic(this, &UEvacGameplayAbility_InteractFinish::OnMontageEnded);
	MontageTask->OnCancelled.AddDynamic(this, &UEvacGameplayAbility_InteractFinish::OnMontageEnded);
	MontageTask->ReadyForActivation();
}

void UEvacGameplayAbility_InteractFinish::OnFinishEndTime()
{
	// Each machine stops its own copy of the montage. The server's stop also reaches the other players.
	MontageStop();
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}

void UEvacGameplayAbility_InteractFinish::OnImpact()
{
	CompleteOnServer();
}

void UEvacGameplayAbility_InteractFinish::OnMontageEnded()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}

void UEvacGameplayAbility_InteractFinish::CompleteOnServer()
{
	AEvacSurvivorCharacter* Character = GetEvacSurvivorFromActorInfo();
	if (bImpactDone || !IsValid(Target) || !IsValid(Character) || !HasAuthority(&CurrentActivationInfo))
	{
		return;
	}
	bImpactDone = true;
	Target->CompleteUse(Character);
}

void UEvacGameplayAbility_InteractFinish::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled)
{
	// The montage blended out before the impact time, or something interrupted it. The target is used either way.
	CompleteOnServer();

	if (const AEvacSurvivorCharacter* Character = GetEvacSurvivor(ActorInfo))
	{
		Character->GetEvacMovement()->SetPassesTeammates(this, /*bPasses=*/false);
	}

	bImpactDone = false;
	Target = nullptr;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
