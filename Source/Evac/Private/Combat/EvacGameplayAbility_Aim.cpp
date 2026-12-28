#include "Combat/EvacGameplayAbility_Aim.h"

#include "Abilities/Tasks/AbilityTask_WaitInputRelease.h"
#include "AbilitySystemComponent.h"
#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacAimComponent.h"
#include "Combat/EvacFirearm.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "EvacGameplayTags.h"

UEvacGameplayAbility_Aim::UEvacGameplayAbility_Aim()
{
	SetAssetTags(FGameplayTagContainer(UE::Evac::GameplayTags::Ability_Aim));
	ActivationOwnedTags.AddTag(UE::Evac::GameplayTags::State_Aiming);
}

bool UEvacGameplayAbility_Aim::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags)
		&& IsValid(UE::Evac::Firearm::GetFirearmInHand(ActorInfo));
}

void UEvacGameplayAbility_Aim::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitOrCancel(/*bReady=*/true, Handle, ActorInfo, ActivationInfo))
	{
		return;
	}
	if (AEvacSurvivorCharacter* Character = GetEvacSurvivor(ActorInfo))
	{
		if (IsLocallyControlled())
		{
			Character->SetAimView(UE::Evac::Firearm::GetFirearmInHand(ActorInfo));
		}
		Character->GetEvacMovement()->SetAimRequested(true);
		// The server replicates this so that the other players see the gun raised.
		Character->GetAim()->SetAimingDownSights(true);
	}
	UAbilityTask_WaitInputRelease* Release = UAbilityTask_WaitInputRelease::WaitInputRelease(this, /*bTestAlreadyReleased=*/true);
	Release->OnRelease.AddDynamic(this, &UEvacGameplayAbility_Aim::OnReleased);
	Release->ReadyForActivation();
}

void UEvacGameplayAbility_Aim::OnReleased(float TimeHeld)
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}

void UEvacGameplayAbility_Aim::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled)
{
	if (AEvacSurvivorCharacter* Character = GetEvacSurvivor(ActorInfo))
	{
		Character->SetAimView(nullptr);
		Character->GetEvacMovement()->SetAimRequested(false);
		Character->GetAim()->SetAimingDownSights(false);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
