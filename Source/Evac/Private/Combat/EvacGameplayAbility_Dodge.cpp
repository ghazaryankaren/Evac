#include "Combat/EvacGameplayAbility_Dodge.h"

#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystemComponent.h"
#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Engine/World.h"
#include "EvacGameplayTags.h"
#include "Vehicle/EvacGasCan.h"

UEvacGameplayAbility_Dodge::UEvacGameplayAbility_Dodge()
{
	SetAssetTags(FGameplayTagContainer(UE::Evac::GameplayTags::Ability_Dodge));
	ActivationOwnedTags.AddTag(UE::Evac::GameplayTags::State_Dodging);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Dodging);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Interacting);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_FinishingInteraction);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Throwing);
	CancelAbilitiesWithTag.AddTag(UE::Evac::GameplayTags::Ability_Melee);
	CancelAbilitiesWithTag.AddTag(UE::Evac::GameplayTags::Ability_Fire);
	CancelAbilitiesWithTag.AddTag(UE::Evac::GameplayTags::Ability_Reload);

	AddEventTrigger(UE::Evac::GameplayTags::Event_Dodge);
}

bool UEvacGameplayAbility_Dodge::TryPickYaw(const FVector& InStick, const float InViewYaw, const float InBodyYaw, float& OutYaw)
{
	const FVector Flat(InStick.X, InStick.Y, 0.f);
	if (Flat.SizeSquared() < FMath::Square(MinStick))
	{
		OutYaw = InBodyYaw;
		return true;
	}
	OutYaw = Flat.Rotation().Yaw;
	return FMath::Abs(FMath::FindDeltaAngleDegrees(InViewYaw, OutYaw)) <= MaxAngle;
}

FGameplayEventData UEvacGameplayAbility_Dodge::MakeEvent(const AActor* Dodger, const float RollYaw)
{
	if (!IsValid(Dodger))
	{
		return FGameplayEventData();
	}
	FGameplayEventData Event;
	Event.EventTag = UE::Evac::GameplayTags::Event_Dodge;
	Event.Instigator = Dodger;
	Event.EventMagnitude = RollYaw;
	return Event;
}

bool UEvacGameplayAbility_Dodge::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	const AEvacSurvivorCharacter* Dodger = GetEvacSurvivor(ActorInfo);
	const UEvacSurvivorDefinition* Survivor = IsValid(Dodger) ? Dodger->GetSurvivor() : nullptr;
	if (!IsValid(Survivor)
		|| !IsValid(Survivor->DodgeMontage)
		|| Dodger->IsInVehicle()
		|| IsValid(Dodger->GetCarriedGasCan())
		|| !Dodger->GetEvacMovement()->IsMovingOnGround())
	{
		return false;
	}
	return FEvacAbilityClock::IsOver(Dodger->GetWorld()->GetTimeSeconds() - Dodger->GetLastDodgeTime(), Survivor->DodgeCooldown,
		IsServerCopy(ActorInfo) ? ServerCooldownTolerance : 0.f);
}

void UEvacGameplayAbility_Dodge::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AEvacSurvivorCharacter* Character = GetEvacSurvivor(ActorInfo);
	const UEvacSurvivorDefinition* Survivor = IsValid(Character) ? Character->GetSurvivor() : nullptr;
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	const bool bReady = IsValid(Character) && IsValid(Survivor) && IsValid(ASC);
	if (!CommitOrCancel(bReady, Handle, ActorInfo, ActivationInfo))
	{
		return;
	}
	DodgeTimeBefore = Character->GetLastDodgeTime();
	Character->SetLastDodgeTime(GetWorld()->GetTimeSeconds());

	// The direction comes with the event, so the server rolls the same way. The body turns that way as it goes down.
	const float Yaw = TriggerEventData != nullptr ? TriggerEventData->EventMagnitude : Character->GetActorRotation().Yaw;
	SetFacing(Yaw);

	UAbilityTask_PlayMontageAndWait* Roll = MakeMontageTask(Survivor->DodgeMontage, /*Rate=*/1.f, /*bStopWhenAbilityEnds=*/true);
	Roll->ReadyForActivation();

	// Minimum travel time, s: the distance is divided by it.
	constexpr float ShortestMove = 0.05f;
	// Maximum speed after the roll, cm/s.
	constexpr float SpeedOnFinish = 250.f;
	const float MoveTime = FMath::Max(ShortestMove, Survivor->DodgeMoveTime);
	UAbilityTask_ApplyRootMotionConstantForce* Travel = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(this,
		TEXT("Dodge"), FRotator(0.f, Yaw, 0.f).Vector(), Survivor->DodgeDistance / MoveTime, MoveTime, /*bIsAdditive=*/false,
		Survivor->DodgeSpeedCurve, ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, SpeedOnFinish,
		/*bEnableGravity=*/true);
	Travel->ReadyForActivation();

	// Both the client and the server set the tag for the start of the dodge. The damage rule reads the server's.
	ASC->AddLooseGameplayTag(UE::Evac::GameplayTags::State_Invulnerable);
	bInvulnerable = true;
	UAbilityTask_WaitDelay* Vulnerable = UAbilityTask_WaitDelay::WaitDelay(this, Survivor->DodgeInvulnerableTime);
	Vulnerable->OnFinish.AddDynamic(this, &UEvacGameplayAbility_Dodge::OnInvulnerableEnd);
	Vulnerable->ReadyForActivation();

	UAbilityTask_WaitDelay* Landed = UAbilityTask_WaitDelay::WaitDelay(this, Survivor->DodgeRecoverTime);
	Landed->OnFinish.AddDynamic(this, &UEvacGameplayAbility_Dodge::OnRecovered);
	Landed->ReadyForActivation();
}

void UEvacGameplayAbility_Dodge::OnActivationRejected()
{
	Super::OnActivationRejected();
	if (AEvacSurvivorCharacter* Character = GetEvacSurvivorFromActorInfo())
	{
		Character->SetLastDodgeTime(DodgeTimeBefore);
	}
}

void UEvacGameplayAbility_Dodge::ClearInvulnerable()
{
	if (!bInvulnerable)
	{
		return;
	}
	bInvulnerable = false;
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->RemoveLooseGameplayTag(UE::Evac::GameplayTags::State_Invulnerable);
	}
}

void UEvacGameplayAbility_Dodge::OnInvulnerableEnd()
{
	ClearInvulnerable();
}

void UEvacGameplayAbility_Dodge::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}

void UEvacGameplayAbility_Dodge::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled)
{
	ClearInvulnerable();
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
