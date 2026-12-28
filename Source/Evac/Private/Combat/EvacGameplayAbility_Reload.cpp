#include "Combat/EvacGameplayAbility_Reload.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Animation/AnimMontage.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacPlayerControlsComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacFirearm.h"
#include "Engine/World.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "EvacGameplayTags.h"

UEvacGameplayAbility_Reload::UEvacGameplayAbility_Reload()
{
	SetAssetTags(FGameplayTagContainer(UE::Evac::GameplayTags::Ability_Reload));
	ActivationOwnedTags.AddTag(UE::Evac::GameplayTags::State_Reloading);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Throwing);
	CancelAbilitiesWithTag.AddTag(UE::Evac::GameplayTags::Ability_Fire);
}

bool UEvacGameplayAbility_Reload::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	const AEvacCharacter* Shooter = GetEvacCharacter(ActorInfo);
	const UEvacEquipmentComponent* Equipment = IsValid(Shooter) ? Shooter->GetEquipment() : nullptr;
	return IsValid(Equipment) && Equipment->GetRoundsToReload() > 0;
}

void UEvacGameplayAbility_Reload::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	const UEvacWeaponDefinition* InHand = UE::Evac::Firearm::GetFirearmInHand(ActorInfo);
	if (!CommitOrCancel(IsValid(InHand), Handle, ActorInfo, ActivationInfo))
	{
		return;
	}
	// Minimum reload time, s: the animation's length is divided by it.
	constexpr float ShortestReload = 0.1f;
	ReloadTime = FMath::Max(ShortestReload, InHand->ReloadTime);
	StartTime = GetWorld()->GetTimeSeconds();
	bRefilled = false;
	if (IsValid(InHand->ReloadMontage))
	{
		// The animation is scaled to the weapon's reload time, so the magazine fills as the hands finish.
		const float Rate = InHand->ReloadMontage->GetPlayLength() / ReloadTime;
		UAbilityTask_PlayMontageAndWait* Montage = MakeMontageTask(InHand->ReloadMontage, Rate, /*bStopWhenAbilityEnds=*/true);
		Montage->OnInterrupted.AddDynamic(this, &UEvacGameplayAbility_Reload::OnMontageCut);
		Montage->OnCancelled.AddDynamic(this, &UEvacGameplayAbility_Reload::OnMontageCut);
		Montage->ReadyForActivation();
	}
	UAbilityTask_WaitDelay* Done = UAbilityTask_WaitDelay::WaitDelay(this, ReloadTime);
	Done->OnFinish.AddDynamic(this, &UEvacGameplayAbility_Reload::OnReloaded);
	Done->ReadyForActivation();
}

void UEvacGameplayAbility_Reload::Refill()
{
	const AEvacCharacter* Shooter = GetEvacCharacterFromActorInfo();
	UEvacEquipmentComponent* Equipment = IsValid(Shooter) ? Shooter->GetEquipment() : nullptr;
	if (bRefilled || !IsValid(Equipment))
	{
		return;
	}
	bRefilled = true;
	// Both machines move the rounds. The server's values, which the equipment component sends to the shooter, win.
	Equipment->ReloadHand();
}

void UEvacGameplayAbility_Reload::OnReloaded()
{
	Refill();
	AEvacSurvivorCharacter* Shooter = GetEvacSurvivorFromActorInfo();
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
	if (IsValid(Shooter))
	{
		// The trigger held through the reload fires on.
		Shooter->GetControls()->ResumeHeldFire();
	}
}

void UEvacGameplayAbility_Reload::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled)
{
	// The shooter's machine may finish first, and then its end reaches the server before the server's own timer fires. The reload
	// counts if it ran long enough here too. Otherwise the server's magazine would stay empty while the shooter sees a full one.
	if (!bWasCancelled && !bRefilled && HasAuthority(&ActivationInfo) && IsValid(GetWorld()))
	{
		const AEvacCharacter* Shooter = GetEvacCharacter(ActorInfo);
		UEvacEquipmentComponent* Equipment = IsValid(Shooter) ? Shooter->GetEquipment() : nullptr;
		if (FEvacAbilityClock::IsOver(GetWorld()->GetTimeSeconds() - StartTime, ReloadTime, LateTolerance))
		{
			Refill();
		}
		else if (IsValid(Equipment))
		{
			// Refused: the server's values did not change, so nothing else would correct the shooter's full magazine.
			Equipment->CorrectOwner();
		}
	}
	bRefilled = false;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UEvacGameplayAbility_Reload::OnMontageCut()
{
	// A pickup or a dodge took over the slot: the magazine stays as it was. Getting hit does not interrupt a reload, because hits
	// move the body with physics.
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
}
