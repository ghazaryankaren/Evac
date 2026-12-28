#include "Combat/EvacGameplayAbility_Melee.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_Repeat.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitInputPress.h"
#include "AbilitySystemComponent.h"
#include "AI/EvacAIDefinition.h"
#include "Animation/AnimMontage.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacCombatTypes.h"
#include "Combat/EvacDamageLibrary.h"
#include "Combat/EvacGameplayCueNotify_Impact.h"
#include "Combat/EvacMeleeComboDefinition.h"
#include "Combat/EvacShotTrace.h"
#include "Engine/World.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "EvacGameplayTags.h"
#include "GameFramework/Controller.h"
#include "Vehicle/EvacVehicle.h"
#include "Vehicle/EvacVehicleSeatsComponent.h"

UEvacGameplayAbility_Melee::UEvacGameplayAbility_Melee()
{
	SetAssetTags(FGameplayTagContainer(UE::Evac::GameplayTags::Ability_Melee));
	ActivationOwnedTags.AddTag(UE::Evac::GameplayTags::State_Attacking);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Interacting);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_FinishingInteraction);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Dodging);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Throwing);
}

bool UEvacGameplayAbility_Melee::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	// Needs a tool in hand that has a combo. A tool is in hand only on foot and without the gas can.
	const AEvacCharacter* Attacker = GetEvacCharacter(ActorInfo);
	const UEvacEquipmentComponent* Equipment = IsValid(Attacker) ? Attacker->GetEquipment() : nullptr;
	const bool bToolInHand = IsValid(Equipment) && Equipment->IsArmedWith(EEvacWeaponSlot::Melee);
	const UEvacWeaponDefinition* InHand = bToolInHand ? Equipment->GetActiveWeapon() : nullptr;
	return IsValid(InHand) && IsValid(InHand->MeleeCombo) && InHand->MeleeCombo->Hits.Num() > 0;
}

void UEvacGameplayAbility_Melee::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	const AEvacCharacter* Character = GetEvacCharacter(ActorInfo);
	const UEvacEquipmentComponent* Equipment = IsValid(Character) ? Character->GetEquipment() : nullptr;
	Weapon = IsValid(Equipment) ? Equipment->GetActiveWeapon() : nullptr;
	Combo = IsValid(Weapon) ? Weapon->MeleeCombo.Get() : nullptr;
	if (!CommitOrCancel(IsValid(Combo) && !Combo->Hits.IsEmpty(), Handle, ActorInfo, ActivationInfo))
	{
		return;
	}

	PendingAsks = 0;
	StartHit(0);
	// The player's own machine reads the input. The server of a remote player follows what that machine accepts.
	if (IsLocallyControlled())
	{
		WaitForPress();
	}
	else if (HasAuthority(&ActivationInfo))
	{
		ListenForAsks();
	}
}

float UEvacGameplayAbility_Melee::GetNow() const
{
	return GetWorld()->GetTimeSeconds();
}

float UEvacGameplayAbility_Melee::GetPlayRate() const
{
	const bool bHasSpeed = IsValid(Weapon) && Weapon->MeleeSpeed > KINDA_SMALL_NUMBER;
	return bHasSpeed ? Weapon->MeleeSpeed : 1.f;
}

void UEvacGameplayAbility_Melee::EndHitTasks()
{
	for (UAbilityTask* Task : HitTasks)
	{
		if (IsValid(Task))
		{
			Task->EndTask();
		}
	}
	HitTasks.Reset();
}

void UEvacGameplayAbility_Melee::StartHit(const int32 Index)
{
	EndHitTasks();
	HitIndex = Index;
	Phase = EPhase::Swinging;
	PhaseStartTime = GetNow();
	bNextAsked = false;
	// Number of bits in PendingAsks, one per hit.
	constexpr int32 NumBits = 32;
	if (Index >= 0 && Index < NumBits && (PendingAsks & (1u << Index)))
	{
		// The press arrived before the server's swing got to this hit.
		bNextAsked = true;
		PendingAsks &= ~(1u << Index);
	}
	HitThisSwing.Reset();
	const FEvacMeleeHit& Hit = Combo->Hits[Index];

	// Each hit is aimed where the camera looks at its start, so the player can turn between hits.
	const AEvacCharacter* Character = GetEvacCharacterFromActorInfo();
	const AController* Controller = Character->GetController();
	const float Yaw = IsValid(Controller) ? Controller->GetControlRotation().Yaw : Character->GetActorRotation().Yaw;
	SetFacing(Yaw);

	ReplaceMontageTask(Hit.Montage);

	UAbilityTask_WaitDelay* SwingEnd = UAbilityTask_WaitDelay::WaitDelay(this, Hit.Length / GetPlayRate());
	SwingEnd->OnFinish.AddDynamic(this, &UEvacGameplayAbility_Melee::OnSwingEnd);
	SwingEnd->ReadyForActivation();
	HitTasks.Add(SwingEnd);

	if (HasAuthority(&CurrentActivationInfo))
	{
		UAbilityTask_WaitDelay* WindowStart = UAbilityTask_WaitDelay::WaitDelay(this, Hit.HitStart / GetPlayRate());
		WindowStart->OnFinish.AddDynamic(this, &UEvacGameplayAbility_Melee::OnHitWindowStart);
		WindowStart->ReadyForActivation();
		HitTasks.Add(WindowStart);
	}
}

void UEvacGameplayAbility_Melee::StartRecovery()
{
	EndHitTasks();
	Phase = EPhase::Recovering;
	PhaseStartTime = GetNow();
	UAnimMontage* Recovery = Combo->Hits[HitIndex].RecoveryMontage;
	if (!IsValid(Recovery))
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
		return;
	}
	ReplaceMontageTask(Recovery);
}

void UEvacGameplayAbility_Melee::ReplaceMontageTask(UAnimMontage* Montage)
{
	// The old task ends without stopping its montage, so the new montage blends over it.
	if (IsValid(MontageTask))
	{
		MontageTask->EndTask();
		MontageTask = nullptr;
	}
	if (!IsValid(Montage))
	{
		return;
	}
	MontageTask = MakeMontageTask(Montage, GetPlayRate(), /*bStopWhenAbilityEnds=*/false);
	if (Phase == EPhase::Recovering)
	{
		// The recovery gives control back as soon as it starts to blend out.
		MontageTask->OnBlendOut.AddDynamic(this, &UEvacGameplayAbility_Melee::OnRecoveryEnded);
		MontageTask->OnCompleted.AddDynamic(this, &UEvacGameplayAbility_Melee::OnRecoveryEnded);
		MontageTask->OnInterrupted.AddDynamic(this, &UEvacGameplayAbility_Melee::OnRecoveryEnded);
		MontageTask->OnCancelled.AddDynamic(this, &UEvacGameplayAbility_Melee::OnRecoveryEnded);
	}
	else
	{
		// A swing ends on its own timer. Only an outside interruption, such as a hit reaction, ends the combo here.
		MontageTask->OnInterrupted.AddDynamic(this, &UEvacGameplayAbility_Melee::OnSwingInterrupted);
		MontageTask->OnCancelled.AddDynamic(this, &UEvacGameplayAbility_Melee::OnSwingInterrupted);
	}
	MontageTask->ReadyForActivation();
}

void UEvacGameplayAbility_Melee::WaitForPress()
{
	UAbilityTask_WaitInputPress* Press = UAbilityTask_WaitInputPress::WaitInputPress(this);
	Press->OnPress.AddDynamic(this, &UEvacGameplayAbility_Melee::OnPress);
	Press->ReadyForActivation();
}

void UEvacGameplayAbility_Melee::OnPress(float TimeWaited)
{
	// Only the player's machine checks the press. The server is told which hit it belonged to (SendAsk).
	if (IsValid(Combo) && HitIndex + 1 < Combo->Hits.Num())
	{
		const int32 AskedAfter = HitIndex;
		const float Elapsed = GetNow() - PhaseStartTime;
		bool bAsked = false;
		if (Phase == EPhase::Swinging)
		{
			const FEvacMeleeHit& Hit = Combo->Hits[HitIndex];
			if (!bNextAsked && UEvacMeleeComboDefinition::CanAcceptNextHit(Hit, Elapsed, GetPlayRate(), Combo->LateGrace))
			{
				bNextAsked = true;
				bAsked = true;
			}
		}
		else if (Elapsed <= Combo->LateGrace)
		{
			// Late, but within the grace period: cut the recovery and start the next hit.
			StartHit(HitIndex + 1);
			bAsked = true;
		}
		if (bAsked && !HasAuthority(&CurrentActivationInfo))
		{
			SendAsk(AskedAfter);
		}
	}
	WaitForPress();
}

EAbilityGenericReplicatedEvent::Type UEvacGameplayAbility_Melee::GetAskEvent(const int32 AskedAfter)
{
	return static_cast<EAbilityGenericReplicatedEvent::Type>(EAbilityGenericReplicatedEvent::GameCustom1 + AskedAfter);
}

void UEvacGameplayAbility_Melee::SendAsk(const int32 AskedAfter)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!IsValid(ASC) || AskedAfter < 0 || AskedAfter >= MaxAsks)
	{
		return;
	}
	// Sent inside the press's prediction window, so the server's next swing matches the one predicted here.
	ASC->ServerSetReplicatedEvent(GetAskEvent(AskedAfter), CurrentSpecHandle, CurrentActivationInfo.GetActivationPredictionKey(),
		ASC->ScopedPredictionKey);
}

void UEvacGameplayAbility_Melee::ListenForAsks()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!IsValid(ASC) || !IsValid(Combo))
	{
		return;
	}
	const int32 Asks = FMath::Min(Combo->Hits.Num() - 1, MaxAsks);
	for (int32 AskedAfter = 0; AskedAfter < Asks; ++AskedAfter)
	{
		// Presses travel separately from the activation. One that has already arrived is handled right away.
		ASC->CallOrAddReplicatedDelegate(GetAskEvent(AskedAfter), CurrentSpecHandle, CurrentActivationInfo.GetActivationPredictionKey(),
			FSimpleMulticastDelegate::FDelegate::CreateUObject(this, &UEvacGameplayAbility_Melee::OnAsk, AskedAfter));
	}
}

void UEvacGameplayAbility_Melee::StopListeningForAsks()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!IsValid(ASC) || !CurrentSpecHandle.IsValid())
	{
		return;
	}
	for (int32 AskedAfter = 0; AskedAfter < MaxAsks; ++AskedAfter)
	{
		ASC->AbilityReplicatedEventDelegate(GetAskEvent(AskedAfter), CurrentSpecHandle, CurrentActivationInfo.GetActivationPredictionKey())
			.RemoveAll(this);
	}
}

void UEvacGameplayAbility_Melee::OnAsk(const int32 AskedAfter)
{
	if (!IsValid(Combo) || !IsActive())
	{
		return;
	}
	switch (UEvacMeleeComboDefinition::ResolveAsk(AskedAfter, HitIndex, Phase == EPhase::Swinging, Combo->Hits.Num()))
	{
	case UEvacMeleeComboDefinition::EAskAction::AskNext:
		bNextAsked = true;
		break;
	case UEvacMeleeComboDefinition::EAskAction::StartNext:
		StartHit(HitIndex + 1);
		break;
	case UEvacMeleeComboDefinition::EAskAction::Remember:
		PendingAsks |= 1u << AskedAfter;
		break;
	case UEvacMeleeComboDefinition::EAskAction::Ignore:
		break;
	default:
		break;
	}
}

void UEvacGameplayAbility_Melee::OnSwingEnd()
{
	if (bNextAsked && HitIndex + 1 < Combo->Hits.Num())
	{
		StartHit(HitIndex + 1);
	}
	else
	{
		StartRecovery();
	}
}

void UEvacGameplayAbility_Melee::OnHitWindowStart()
{
	const FEvacMeleeHit& Hit = Combo->Hits[HitIndex];
	// Keeps the interval above zero, because the window is divided by it, s.
	constexpr float ShortestInterval = 0.01f;
	const float Window = FMath::Max(0.f, (Hit.HitEnd - Hit.HitStart) / GetPlayRate());
	const float Interval = FMath::Max(ShortestInterval, Combo->SweepInterval);
	// The first sweep runs immediately, then one per interval until the end of the window.
	UAbilityTask_Repeat* Sweeps = UAbilityTask_Repeat::RepeatAction(this, Interval, FMath::FloorToInt(Window / Interval) + 1);
	Sweeps->OnPerformAction.AddDynamic(this, &UEvacGameplayAbility_Melee::OnSweep);
	Sweeps->ReadyForActivation();
	HitTasks.Add(Sweeps);
}

void UEvacGameplayAbility_Melee::OnSweep(int32 ActionNumber)
{
	SweepOnServer();
}

void UEvacGameplayAbility_Melee::SweepOnServer()
{
	UWorld* World = GetWorld();
	AEvacCharacter* Character = GetEvacCharacterFromActorInfo();
	if (!IsActive() || !IsValid(World) || !IsValid(Character) || !HasAuthority(&CurrentActivationInfo))
	{
		return;
	}
	const FVector Start = Character->GetActorLocation() + FVector::UpVector * Combo->SweepHeight;
	const FVector End = Start + Character->GetActorForwardVector() * Combo->Reach;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacMelee), /*bInTraceComplex=*/false, Character);
	TArray<FHitResult> Hits;
	FCollisionObjectQueryParams Objects(ECC_Pawn);
	// A character in a vehicle is hit through the vehicle.
	Objects.AddObjectTypesToQuery(ECC_Vehicle);
	World->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, Objects, FCollisionShape::MakeSphere(Combo->Radius), Params);

	EEvacTeam OwnTeam = EEvacTeam::Survivors;
	const bool bHasTeam = UEvacDamageLibrary::TryGetTeam(Character, OwnTeam);
	for (const FHitResult& Found : Hits)
	{
		AEvacCharacter* Target = Cast<AEvacCharacter>(Found.GetActor());
		float DamageMultiplier = 1.f;
		if (const AEvacVehicle* Vehicle = Cast<AEvacVehicle>(Found.GetActor()))
		{
			Target = Vehicle->GetSeats()->GetOccupantHitAt(Found.ImpactPoint, DamageMultiplier);
		}
		if (const UEvacAIDefinition* AI = Character->GetAIDefinition())
		{
			DamageMultiplier *= AI->DamageMultiplier;
		}
		if (!IsValid(Target)
			|| Target->IsDead()
			|| HitThisSwing.Contains(Target)
			|| FEvacShotTrace::IsCoveredFromBlow(Character, Target))
		{
			continue;
		}
		// Teammates are skipped entirely: no damage, just like in the damage rule, and no flinch.
		EEvacTeam TargetTeam = EEvacTeam::Survivors;
		if (bHasTeam && UEvacDamageLibrary::TryGetTeam(Target, TargetTeam) && TargetTeam == OwnTeam)
		{
			continue;
		}
		HitThisSwing.Add(Target);
		// Start the trace at the attacker: the target's hit reaction takes its direction from the trace start.
		FHitResult Hit = Found;
		Hit.TraceStart = Character->GetActorLocation();
		if (UEvacDamageLibrary::ApplyDamage(Character, Target, Weapon->MeleeDamage * DamageMultiplier, Hit, /*OwnSideShare=*/0.f,
				UE::Evac::GameplayTags::Damage_Melee))
		{
			// The server decides the hit, so it also starts the cue for everyone.
			if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
			{
				ASC->ExecuteGameplayCue(UE::Evac::GameplayTags::GameplayCue_Melee_Hit,
					UEvacGameplayCueNotify_Impact::MakeParameters(Character, Found));
			}
		}
	}
}

void UEvacGameplayAbility_Melee::OnSwingInterrupted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/true);
}

void UEvacGameplayAbility_Melee::OnRecoveryEnded()
{
	if (Phase == EPhase::Recovering)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
	}
}

void UEvacGameplayAbility_Melee::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled)
{
	StopListeningForAsks();
	PendingAsks = 0;
	EndHitTasks();
	if (IsValid(MontageTask))
	{
		MontageTask->EndTask();
		MontageTask = nullptr;
	}
	if (bWasCancelled)
	{
		// Canceled by a step, a dodge, a weapon switch or death. Stop the swing or its recovery, because these montages take over
		// the whole body and the legs must go back to walking. If a hit reaction cut the swing, that is a different montage and
		// it keeps playing.
		if (const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			const bool bHasHit = IsValid(Combo) && Combo->Hits.IsValidIndex(HitIndex);
			const FEvacMeleeHit* Hit = bHasHit ? &Combo->Hits[HitIndex] : nullptr;
			const UAnimMontage* Playing = ASC->GetCurrentMontage();
			if (Hit != nullptr && IsValid(Playing) && (Playing == Hit->Montage || Playing == Hit->RecoveryMontage))
			{
				constexpr float BlendOut = 0.1f;
				MontageStop(BlendOut);
			}
		}
	}
	Weapon = nullptr;
	Combo = nullptr;
	HitThisSwing.Reset();
	Phase = EPhase::Swinging;

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
