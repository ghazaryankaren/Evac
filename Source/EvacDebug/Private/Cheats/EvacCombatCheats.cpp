#include "Cheats/EvacCombatCheats.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "EngineUtils.h"
#include "EvacDebug.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "GameplayTagContainer.h"
#include "GenericTeamAgentInterface.h"
#include "UObject/SoftObjectPath.h"

namespace EvacCombatCheats
{
	/**
	 * The game's tags and its damage effect. Looked up by name, so that the game does not have to export anything for a cheat.
	 */
	const TCHAR* const InvulnerableTag = TEXT("State.Invulnerable");
	const TCHAR* const DeadTag = TEXT("State.Dead");
	const TCHAR* const DamageTag = TEXT("SetByCaller.Damage");
	const TCHAR* const DamageEffect = TEXT("/Script/Evac.EvacDamageEffect");

	/** More than any enemy's health. */
	constexpr float DeadlyDamage = 100000.f;
}

void UEvacCombatCheats::EvacInvulnerable(bool bInvulnerable)
{
	APlayerController* PlayerController = GetPlayerController();
	if (!IsValid(PlayerController))
	{
		return;
	}
	ClearInvulnerable();
	const APawn* Survivor = PlayerController->GetPawn();
	if (bInvulnerable)
	{
		UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Survivor);
		const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(EvacCombatCheats::InvulnerableTag, /*ErrorIfNotFound=*/false);
		if (!IsValid(AbilitySystem) || !Tag.IsValid())
		{
			UE_LOG(LogEvacDebug, Warning, TEXT("EvacInvulnerable does nothing: %s controls no survivor on foot, or there is no tag %s"),
				*PlayerController->GetName(), EvacCombatCheats::InvulnerableTag);
			PlayerController->ClientMessage(TEXT("EvacInvulnerable does nothing"));
			return;
		}
		AbilitySystem->AddLooseGameplayTag(Tag);
		InvulnerableSystem = AbilitySystem;
	}
	UE_LOG(LogEvacDebug, Log, TEXT("Cheats: %s invulnerable %d, local player %d"), *GetNameSafe(Survivor), bInvulnerable ? 1 : 0,
		PlayerController->IsLocalController() ? 1 : 0);
	// The command may come from a client, whose own log says nothing about what the server did.
	PlayerController->ClientMessage(bInvulnerable ? TEXT("Invulnerable on") : TEXT("Invulnerable off"));
}

void UEvacCombatCheats::EvacKillEnemies(float Meters)
{
	const APlayerController* PlayerController = GetPlayerController();
	const APawn* Survivor = IsValid(PlayerController) ? PlayerController->GetPawn() : nullptr;
	const IGenericTeamAgentInterface* SurvivorSide = Cast<IGenericTeamAgentInterface>(Survivor);
	UAbilitySystemComponent* Attacker = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Survivor);
	const TSubclassOf<UGameplayEffect> Effect = FSoftClassPath(EvacCombatCheats::DamageEffect).ResolveClass();
	if (SurvivorSide == nullptr || !IsValid(Attacker) || !IsValid(Effect))
	{
		UE_LOG(LogEvacDebug, Warning, TEXT("EvacKillEnemies does nothing: %s controls no survivor on foot, or there is no effect %s"),
			*GetNameSafe(PlayerController), EvacCombatCheats::DamageEffect);
		return;
	}
	const FGameplayTag DeadTag = FGameplayTag::RequestGameplayTag(EvacCombatCheats::DeadTag);
	const FGameplayEffectSpecHandle Spec = Attacker->MakeOutgoingSpec(Effect, 1.f, Attacker->MakeEffectContext());
	Spec.Data->SetSetByCallerMagnitude(FGameplayTag::RequestGameplayTag(EvacCombatCheats::DamageTag), EvacCombatCheats::DeadlyDamage);
	int32 Killed = 0;
	for (const ACharacter* Character : TActorRange<ACharacter>(Survivor->GetWorld()))
	{
		const IGenericTeamAgentInterface* Side = Cast<IGenericTeamAgentInterface>(Character);
		if (Side == nullptr || Side->GetGenericTeamId() == SurvivorSide->GetGenericTeamId())
		{
			continue;
		}
		UAbilitySystemComponent* Target = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Character);
		const bool bInReach = FVector::Dist(Character->GetActorLocation(), Survivor->GetActorLocation()) <= Meters * 100.f;
		if (bInReach && IsValid(Target) && !Target->HasMatchingGameplayTag(DeadTag))
		{
			Attacker->ApplyGameplayEffectSpecToTarget(*Spec.Data, Target);
			++Killed;
		}
	}
	UE_LOG(LogEvacDebug, Log, TEXT("Cheats: %d enemies killed within %.0f m of %s"), Killed, Meters, *Survivor->GetName());
}

void UEvacCombatCheats::AddedToCheatManager_Implementation()
{
	Super::AddedToCheatManager_Implementation();
	APlayerController* PlayerController = GetPlayerController();
	if (IsValid(PlayerController) && PlayerController->GetNetMode() == NM_Client)
	{
		UE_LOG(LogEvacDebug, Log, TEXT("Cheats: %s asks the server for cheats too"), *PlayerController->GetName());
		PlayerController->ServerExec(TEXT("EnableCheats"));
	}
}

void UEvacCombatCheats::RemovedFromCheatManager_Implementation()
{
	ClearInvulnerable();
	Super::RemovedFromCheatManager_Implementation();
}

void UEvacCombatCheats::ClearInvulnerable()
{
	if (UAbilitySystemComponent* AbilitySystem = InvulnerableSystem.Get())
	{
		AbilitySystem->RemoveLooseGameplayTag(FGameplayTag::RequestGameplayTag(EvacCombatCheats::InvulnerableTag));
	}
	InvulnerableSystem.Reset();
}
