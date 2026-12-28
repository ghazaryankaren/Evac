#include "Waves/EvacGameplayAbility_SignalSmoke.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacGrenadeDefinition.h"
#include "Components/SkeletalMeshComponent.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "Evac.h"
#include "EvacGameplayTags.h"
#include "Interaction/EvacAbilityTask_WalkTo.h"
#include "Waves/EvacHoldPoint.h"
#include "Waves/EvacSignalSmokeDefinition.h"

UEvacGameplayAbility_SignalSmoke::UEvacGameplayAbility_SignalSmoke()
{
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;
	ActivationOwnedTags.AddTag(UE::Evac::GameplayTags::State_Throwing);
	CancelAbilitiesWithTag.AddTag(UE::Evac::GameplayTags::Ability_Fire);
}

void UEvacGameplayAbility_SignalSmoke::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	const AEvacSurvivorCharacter* Thrower = GetEvacSurvivor(ActorInfo);
	const AEvacHoldPoint* Pad = Cast<AEvacHoldPoint>(GetCurrentSourceObject());
	const UEvacSignalSmokeDefinition* Smoke = IsValid(Pad) ? Pad->GetSignalSmoke() : nullptr;
	const UEvacGrenadeDefinition* Throw = IsValid(Smoke) ? Smoke->Throw.Get() : nullptr;
	if (!IsValid(Thrower) || !IsValid(Throw) || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: no smoke is thrown onto pad %s (smoke %s, throw %s)"), *GetNameSafe(Thrower), *GetNameSafe(Pad),
			*GetNameSafe(Smoke), *GetNameSafe(Throw));
		EndAbility(Handle, ActorInfo, ActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}
	const FVector ToPad = (Pad->GetSmokeSpot() - Thrower->GetActorLocation()) * FVector(1.f, 1.f, 0.f);
	// Closer than this the spot is underfoot and gives no direction, cm.
	constexpr float NearestPad = 50.f;
	PadYaw = ToPad.SizeSquared() > FMath::Square(NearestPad) ? ToPad.Rotation().Yaw : Thrower->GetActorRotation().Yaw;
	// Walk to the thrower's own location, because only the turn is needed. Time limit, s.
	constexpr float LongestTurn = 0.9f;
	UEvacAbilityTask_WalkTo* Turn = UEvacAbilityTask_WalkTo::WalkTo(this, Thrower->GetActorLocation(), PadYaw, LongestTurn);
	Turn->OnDone.AddDynamic(this, &UEvacGameplayAbility_SignalSmoke::OnTurned);
	Turn->ReadyForActivation();
}

void UEvacGameplayAbility_SignalSmoke::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled)
{
	AEvacHoldPoint* Pad = Cast<AEvacHoldPoint>(GetSourceObject(Handle, ActorInfo));
	const bool bCutShort = !bReleased && IsEndAbilityValid(Handle, ActorInfo) && HasAuthority(&ActivationInfo);
	// Set before the call below, which may end the ability again.
	bReleased = true;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
	if (bCutShort && IsValid(Pad))
	{
		// The thrower went down with the can still in hand. The helicopter still needs its smoke.
		Pad->DropSignalSmoke();
	}
}

void UEvacGameplayAbility_SignalSmoke::OnTurned(bool bArrived)
{
	const AEvacSurvivorCharacter* Thrower = GetEvacSurvivorFromActorInfo();
	const AEvacHoldPoint* Pad = Cast<AEvacHoldPoint>(GetCurrentSourceObject());
	const UEvacSignalSmokeDefinition* Smoke = IsValid(Pad) ? Pad->GetSignalSmoke() : nullptr;
	const UEvacGrenadeDefinition* Throw = IsValid(Smoke) ? Smoke->Throw.Get() : nullptr;
	if (!IsValid(Thrower) || !IsValid(Throw))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: the smoke throw ends before the can flies (throw %s)"),
			*GetNameSafe(Thrower), *GetNameSafe(Throw));
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
		return;
	}
	SetFacing(PadYaw);
	const bool bFirearmInHand = Thrower->GetEquipment()->IsArmedWith(EEvacWeaponSlot::Firearm);
	if (UAnimMontage* Montage = Throw->GetThrowMontage(bFirearmInHand))
	{
		UAbilityTask_PlayMontageAndWait* Play = MakeMontageTask(Montage, /*Rate=*/1.f, /*bStopWhenAbilityEnds=*/false);
		Play->ReadyForActivation();
	}
	UAbilityTask_WaitDelay* Release = UAbilityTask_WaitDelay::WaitDelay(this, FMath::Max(0.f, Throw->ReleaseTime));
	Release->OnFinish.AddDynamic(this, &UEvacGameplayAbility_SignalSmoke::OnRelease);
	Release->ReadyForActivation();
}

void UEvacGameplayAbility_SignalSmoke::OnRelease()
{
	if (HasAuthority(&CurrentActivationInfo))
	{
		AEvacSurvivorCharacter* Thrower = GetEvacSurvivorFromActorInfo();
		AEvacHoldPoint* Pad = Cast<AEvacHoldPoint>(GetCurrentSourceObject());
		const UEvacSignalSmokeDefinition* Smoke = IsValid(Pad) ? Pad->GetSignalSmoke() : nullptr;
		const UEvacGrenadeDefinition* Throw = IsValid(Smoke) ? Smoke->Throw.Get() : nullptr;
		if (IsValid(Thrower) && IsValid(Throw))
		{
			bReleased = true;
			Pad->SpawnSignalSmoke(Thrower->GetMesh()->GetSocketLocation(Throw->HandBone), Thrower);
		}
	}
	// Keep facing the pad while the arm follows through, s.
	constexpr float FollowThroughSeconds = 0.25f;
	UAbilityTask_WaitDelay* Done = UAbilityTask_WaitDelay::WaitDelay(this, FollowThroughSeconds);
	Done->OnFinish.AddDynamic(this, &UEvacGameplayAbility_SignalSmoke::OnThrowDone);
	Done->ReadyForActivation();
}

void UEvacGameplayAbility_SignalSmoke::OnThrowDone()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
}
