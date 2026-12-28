#include "EvacGameMode.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Engine/World.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Evac.h"
#include "EvacGameplayTags.h"
#include "EvacGameSession.h"
#include "EvacGameState.h"
#include "EvacPlayerController.h"
#include "EvacPlayerState.h"
#include "GameFramework/PlayerController.h"
#include "Match/EvacBotSurvivorComponent.h"
#include "Match/EvacMatchItems.h"
#include "Match/EvacReturnComponent.h"
#include "UI/Game/EvacHUD.h"
#include "Vehicle/EvacTurretLinkComponent.h"

AEvacGameMode::AEvacGameMode()
{
	GameStateClass = AEvacGameState::StaticClass();
	GameSessionClass = AEvacGameSession::StaticClass();
	PlayerStateClass = AEvacPlayerState::StaticClass();
	HUDClass = AEvacHUD::StaticClass();

	ReturnComponent = CreateDefaultSubobject<UEvacReturnComponent>(TEXT("Return"));
	BotSurvivorComponent = CreateDefaultSubobject<UEvacBotSurvivorComponent>(TEXT("BotSurvivor"));
}

APawn* AEvacGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform)
{
	UClass* PawnClass = GetDefaultPawnClassForController(NewPlayer);
	if (!IsValid(PawnClass) || !PawnClass->IsChildOf<AEvacSurvivorCharacter>())
	{
		return Super::SpawnDefaultPawnAtTransform_Implementation(NewPlayer, SpawnTransform);
	}

	// Deferred, so that the survivor is set before BeginPlay and before the first replication. Clients would otherwise see the
	// default survivor for a moment.
	FActorSpawnParameters SpawnParams;
	SpawnParams.Instigator = GetInstigator();
	SpawnParams.ObjectFlags |= RF_Transient;
	SpawnParams.bDeferConstruction = true;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	AEvacSurvivorCharacter* Character = GetWorld()->SpawnActor<AEvacSurvivorCharacter>(PawnClass, SpawnTransform, SpawnParams);
	if (!IsValid(Character))
	{
		UE_LOG(LogEvac, Error, TEXT("Game: no %s for %s, the spawn at %s failed"), *GetNameSafe(PawnClass), *GetNameSafe(NewPlayer),
			*SpawnTransform.GetLocation().ToCompactString());
		return nullptr;
	}

	const AEvacPlayerState* Player = IsValid(NewPlayer) ? NewPlayer->GetPlayerState<AEvacPlayerState>() : nullptr;
	const UEvacSurvivorDefinition* Chosen = IsValid(Player) ? Player->GetChosenSurvivor() : nullptr;
	if (IsValid(Chosen) && IsSurvivorFree(Chosen, Character))
	{
		Character->SetSurvivor(Chosen);
	}
	else if (const UEvacSurvivorDefinition* Survivor = ChooseFreeSurvivor(Character))
	{
		Character->SetSurvivor(Survivor);
	}
	UE_LOG(LogEvac, Log, TEXT("Game: %s plays %s (picked in the lobby: %s)"), IsValid(Player) ? *Player->GetPlayerName() : TEXT("?"),
		*GetNameSafe(Character->GetSurvivor()), *GetNameSafe(Chosen));
	Character->FinishSpawning(SpawnTransform);
	return Character;
}

bool AEvacGameMode::IsSurvivorFree(const UEvacSurvivorDefinition* Survivor, const AEvacSurvivorCharacter* ForCharacter) const
{
	for (const AEvacSurvivorCharacter* Taken : AEvacSurvivorCharacter::FindAll(GetWorld()))
	{
		if (Taken != ForCharacter && Taken->GetSurvivor() == Survivor)
		{
			return false;
		}
	}
	return true;
}

const UEvacSurvivorDefinition* AEvacGameMode::ChooseFreeSurvivor(const AEvacSurvivorCharacter* ForCharacter) const
{
	for (const UEvacSurvivorDefinition* Candidate : SurvivorOrder)
	{
		if (IsSurvivorFree(Candidate, ForCharacter))
		{
			return Candidate;
		}
	}
	return nullptr;
}

void AEvacGameMode::OnWeaponTaken()
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const AEvacPlayerController* Player = Cast<AEvacPlayerController>(It->Get());
		const AEvacSurvivorCharacter* Survivor = IsValid(Player) ? Player->GetSurvivorCharacter() : nullptr;
		// A player who is still joining has no survivor yet.
		if (!IsValid(Survivor) || !Survivor->GetEquipment()->HasAnyWeapon())
		{
			return;
		}
	}
	AEvacGameState::ReportObjective(this, UE::Evac::GameplayTags::Objective_PlayersArmed);
}

void AEvacGameMode::BeginPlay()
{
	Super::BeginPlay();
	if (AEvacGameState* EvacGameState = GetGameState<AEvacGameState>())
	{
		EvacGameState->StartMatchClock();
	}
	BotSurvivorComponent->StartJoinTimer();
	FEvacMatchItems::KeepOneGasCan(GetWorld());
}

void AEvacGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// The player reports the shots of a vehicle's gun through this component, so it has to exist before anyone gets in.
	UEvacTurretLinkComponent::Ensure(NewPlayer);

	if (!BotSurvivorComponent->HandOverToPlayer(NewPlayer))
	{
		Super::HandleStartingNewPlayer_Implementation(NewPlayer);
	}
}

void AEvacGameMode::EndMatch()
{
	AEvacGameState* EvacGameState = GetGameState<AEvacGameState>();
	if (!IsValid(EvacGameState) || EvacGameState->IsMatchOver())
	{
		return;
	}
	EvacGameState->EndMatch();
	ReturnComponent->CancelReturn();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		// Both calls run on the player's own machine. The results screen takes the other keys there.
		if (APlayerController* Player = It->Get())
		{
			Player->ClientIgnoreMoveInput(true);
			Player->ClientIgnoreLookInput(true);
		}
	}
}
