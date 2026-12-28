#include "Combat/EvacGameplayAbility_Grenade.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Combat/EvacGrenade.h"
#include "Combat/EvacGrenadeDefinition.h"
#include "Combat/EvacThrowPreviewComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "Evac.h"
#include "EvacGameplayTags.h"
#include "GameFramework/Controller.h"
#include "Vehicle/EvacGasCan.h"

UEvacGameplayAbility_Grenade::UEvacGameplayAbility_Grenade()
{
	SetAssetTags(FGameplayTagContainer(UE::Evac::GameplayTags::Ability_Grenade));
	ActivationOwnedTags.AddTag(UE::Evac::GameplayTags::State_Throwing);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Throwing);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Dodging);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Attacking);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Reloading);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Interacting);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_FinishingInteraction);
	CancelAbilitiesWithTag.AddTag(UE::Evac::GameplayTags::Ability_Fire);
}

bool UEvacGameplayAbility_Grenade::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	const AEvacSurvivorCharacter* Thrower = GetEvacSurvivor(ActorInfo);
	const UEvacSurvivorDefinition* Survivor = IsValid(Thrower) ? Thrower->GetSurvivor() : nullptr;
	const UEvacGrenadeDefinition* Definition = IsValid(Survivor) ? Survivor->Grenade.Get() : nullptr;
	if (!IsValid(Definition) || Thrower->IsInVehicle() || IsValid(Thrower->GetCarriedGasCan()))
	{
		return false;
	}
	return FEvacAbilityClock::IsOver(Thrower->GetWorld()->GetTimeSeconds() - Thrower->GetLastGrenadeTime(), Definition->Cooldown,
		IsServerCopy(ActorInfo) ? ServerCooldownTolerance : 0.f);
}

void UEvacGameplayAbility_Grenade::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AEvacSurvivorCharacter* Character = GetEvacSurvivor(ActorInfo);
	const UEvacSurvivorDefinition* Survivor = IsValid(Character) ? Character->GetSurvivor() : nullptr;
	Grenade = IsValid(Survivor) ? Survivor->Grenade.Get() : nullptr;
	if (!CommitOrCancel(IsValid(Character) && IsValid(Grenade), Handle, ActorInfo, ActivationInfo))
	{
		return;
	}
	bReleased = false;
	GrenadeTimeBefore = Character->GetLastGrenadeTime();
	Character->SetLastGrenadeTime(GetWorld()->GetTimeSeconds());

	// With a gun, the additive throw plays; with empty hands or a tool, only the arm takes the throw pose.
	const bool bGunInHands = Character->GetEquipment()->IsArmedWith(EEvacWeaponSlot::Firearm);
	if (UAnimMontage* Montage = Grenade->GetThrowMontage(bGunInHands))
	{
		// The montage keeps playing after the ability ends, so the arm can finish its swing.
		UAbilityTask_PlayMontageAndWait* Throw = MakeMontageTask(Montage, /*Rate=*/1.f, /*bStopWhenAbilityEnds=*/false);
		Throw->ReadyForActivation();
	}
	UAbilityTask_WaitDelay* Release = UAbilityTask_WaitDelay::WaitDelay(this, FMath::Max(0.f, Grenade->ReleaseTime));
	Release->OnFinish.AddDynamic(this, &UEvacGameplayAbility_Grenade::OnRelease);
	Release->ReadyForActivation();
}

void UEvacGameplayAbility_Grenade::OnActivationRejected()
{
	Super::OnActivationRejected();
	if (AEvacSurvivorCharacter* Character = GetEvacSurvivorFromActorInfo())
	{
		Character->SetLastGrenadeTime(GrenadeTimeBefore);
	}
}

void UEvacGameplayAbility_Grenade::OnRelease()
{
	bReleased = true;
	if (HasAuthority(&CurrentActivationInfo))
	{
		SpawnGrenade();
	}
	// Time for the arm to follow through before anything else may start, s.
	constexpr float FollowThrough = 0.25f;
	UAbilityTask_WaitDelay* Done = UAbilityTask_WaitDelay::WaitDelay(this, FollowThrough);
	Done->OnFinish.AddDynamic(this, &UEvacGameplayAbility_Grenade::OnThrowDone);
	Done->ReadyForActivation();
}

void UEvacGameplayAbility_Grenade::OnThrowDone()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}

void UEvacGameplayAbility_Grenade::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled)
{
	// If the activation reached the server late, the thrower's machine finishes first, and its end arrives before the server's own
	// release. The thrower has already seen the grenade leave the hand, so spawn it here too.
	if (IsActive() && !bWasCancelled && !bReleased && HasAuthority(&ActivationInfo))
	{
		bReleased = true;
		SpawnGrenade();
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UEvacGameplayAbility_Grenade::SpawnGrenade()
{
	UWorld* World = GetWorld();
	AEvacSurvivorCharacter* Character = GetEvacSurvivorFromActorInfo();
	if (!IsValid(World) || !IsValid(Character) || !IsValid(Grenade))
	{
		return;
	}
	// The grenade starts where the arc shown to the thrower starts: at the hand, aimed along the camera and slightly up.
	const AController* Controller = Character->GetController();
	const FRotator Aim = IsValid(Controller) ? Controller->GetControlRotation() : Character->GetActorRotation();
	const FVector Hand = FEvacThrowPath::GetStart(Character, Grenade, Aim);
	const FVector Velocity = Grenade->GetLaunchVelocity(Aim);

	const FTransform SpawnTransform(Velocity.Rotation(), Hand);
	AEvacGrenade* Thrown = World->SpawnActorDeferred<AEvacGrenade>(AEvacGrenade::StaticClass(), SpawnTransform, Character, Character,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!IsValid(Thrown))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: the grenade %s could not be spawned at %s"), *Character->GetName(), *Grenade->GetName(),
			*Hand.ToCompactString());
		return;
	}
	Thrown->Launch(Grenade, Velocity);
	Thrown->FinishSpawning(SpawnTransform);
}
