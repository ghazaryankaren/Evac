#include "Combat/EvacGameplayAbility.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "EvacGameplayTags.h"

UEvacGameplayAbility::UEvacGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Dead);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_GettingUp);
}

AEvacCharacter* UEvacGameplayAbility::GetEvacCharacter(const FGameplayAbilityActorInfo* ActorInfo)
{
	return ActorInfo != nullptr ? Cast<AEvacCharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
}

AEvacCharacter* UEvacGameplayAbility::GetEvacCharacterFromActorInfo() const
{
	return GetEvacCharacter(CurrentActorInfo);
}

AEvacSurvivorCharacter* UEvacGameplayAbility::GetEvacSurvivor(const FGameplayAbilityActorInfo* ActorInfo)
{
	return Cast<AEvacSurvivorCharacter>(GetEvacCharacter(ActorInfo));
}

AEvacSurvivorCharacter* UEvacGameplayAbility::GetEvacSurvivorFromActorInfo() const
{
	return GetEvacSurvivor(CurrentActorInfo);
}

bool UEvacGameplayAbility::IsServerCopy(const FGameplayAbilityActorInfo* ActorInfo)
{
	return ActorInfo != nullptr && ActorInfo->IsNetAuthority() && !ActorInfo->IsLocallyControlled();
}

void UEvacGameplayAbility::AddEventTrigger(const FGameplayTag& EventTag)
{
	FAbilityTriggerData Trigger;
	Trigger.TriggerTag = EventTag;
	Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(Trigger);
}

bool UEvacGameplayAbility::CommitOrCancel(const bool bReady, const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo)
{
	if (bReady && CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		return true;
	}
	EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
	return false;
}

void UEvacGameplayAbility::SetFacing(const float Yaw)
{
	const AEvacCharacter* Character = GetEvacCharacterFromActorInfo();
	if (UEvacMovementComponent* Movement = IsValid(Character) ? Character->GetEvacMovement() : nullptr)
	{
		Movement->SetFacingOverride(this, Yaw);
	}
}

UAbilityTask_PlayMontageAndWait* UEvacGameplayAbility::MakeMontageTask(UAnimMontage* Montage, const float Rate,
	const bool bStopWhenAbilityEnds)
{
	return UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Montage, Rate, NAME_None, bStopWhenAbilityEnds);
}

void UEvacGameplayAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled)
{
	const AEvacCharacter* Character = GetEvacCharacter(ActorInfo);
	if (UEvacMovementComponent* Movement = IsValid(Character) ? Character->GetEvacMovement() : nullptr)
	{
		// Does nothing if this ability never set the facing.
		Movement->ClearFacingOverride(this);
	}
	if (ActivationInfo.ActivationMode == EGameplayAbilityActivationMode::Rejected)
	{
		OnActivationRejected();
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
