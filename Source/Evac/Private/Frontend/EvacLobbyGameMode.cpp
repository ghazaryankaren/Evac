#include "Frontend/EvacLobbyGameMode.h"

#include "Characters/EvacSurvivorDefinition.h"
#include "Engine/World.h"
#include "Evac.h"
#include "EvacGameSession.h"
#include "EvacPlayerState.h"
#include "Frontend/EvacFrontendHUD.h"
#include "Frontend/EvacLobbyGameState.h"
#include "Frontend/EvacLobbyPlayerController.h"
#include "GameFramework/PlayerController.h"
#include "Settings/EvacMapSettings.h"

AEvacLobbyGameMode::AEvacLobbyGameMode()
{
	DefaultPawnClass = nullptr;
	HUDClass = AEvacFrontendHUD::StaticClass();
	PlayerControllerClass = AEvacLobbyPlayerController::StaticClass();
	PlayerStateClass = AEvacPlayerState::StaticClass();
	GameStateClass = AEvacLobbyGameState::StaticClass();
	GameSessionClass = AEvacGameSession::StaticClass();
	// Carries the player states, with the picks on them, into the game.
	bUseSeamlessTravel = true;
}

void AEvacLobbyGameMode::BeginPlay()
{
	Super::BeginPlay();
	if (Survivors.IsEmpty())
	{
		UE_LOG(LogEvac, Warning, TEXT("Lobby: %s has no survivors to pick from"), *GetName());
	}
	if (AEvacLobbyGameState* Lobby = GetGameState<AEvacLobbyGameState>())
	{
		Lobby->SetSurvivors(Survivors);
	}
}

void AEvacLobbyGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	AEvacPlayerState* Joined = IsValid(NewPlayer) ? NewPlayer->GetPlayerState<AEvacPlayerState>() : nullptr;
	if (!IsValid(Joined))
	{
		UE_LOG(LogEvac, Warning, TEXT("Lobby: %s came without an AEvacPlayerState, no survivor for them"), *GetNameSafe(NewPlayer));
		return;
	}
	// On a listen server, the host is the player with the local controller.
	Joined->SetHost(NewPlayer->IsLocalController());
	for (const UEvacSurvivorDefinition* Survivor : Survivors)
	{
		if (!IsTakenByAnother(Survivor, Joined))
		{
			Joined->SetChosenSurvivor(Survivor);
			break;
		}
	}
	if (!IsValid(Joined->GetChosenSurvivor()))
	{
		UE_LOG(LogEvac, Warning, TEXT("Lobby: none of the %d survivors is free for %s"), Survivors.Num(), *Joined->GetPlayerName());
	}
}

bool AEvacLobbyGameMode::IsTakenByAnother(const UEvacSurvivorDefinition* Survivor, const AEvacPlayerState* Player) const
{
	const AEvacLobbyGameState* Lobby = GetGameState<AEvacLobbyGameState>();
	const AEvacPlayerState* Holder = IsValid(Lobby) ? Lobby->FindHolder(Survivor) : nullptr;
	return IsValid(Holder) && Holder != Player;
}

void AEvacLobbyGameMode::ChooseSurvivor(AEvacPlayerState* Player, const int32 Index)
{
	if (!IsValid(Player) || !Survivors.IsValidIndex(Index))
	{
		UE_LOG(LogEvac, Warning, TEXT("Lobby: %s cannot pick survivor %d of %d"), *GetNameSafe(Player), Index, Survivors.Num());
		return;
	}
	if (IsTakenByAnother(Survivors[Index], Player))
	{
		UE_LOG(LogEvac, Log, TEXT("Lobby: %s asks for %s, who is taken"), *Player->GetPlayerName(), *GetNameSafe(Survivors[Index]));
		return;
	}
	Player->SetChosenSurvivor(Survivors[Index]);
	UE_LOG(LogEvac, Log, TEXT("Lobby: %s picked %s"), *Player->GetPlayerName(), *GetNameSafe(Survivors[Index]));
}

void AEvacLobbyGameMode::StartGame(APlayerController* Requester)
{
	if (!IsValid(Requester) || !Requester->IsLocalController())
	{
		UE_LOG(LogEvac, Warning, TEXT("Lobby: start refused to %s, only the host starts"), *GetNameSafe(Requester));
		return;
	}
	UWorld* World = GetWorld();
	if (!IsValid(World) || World->IsInSeamlessTravel() || !World->NextURL.IsEmpty())
	{
		// Already traveling.
		return;
	}
	int32 ReadyGuests = 0;
	for (const APlayerState* Each : GameState->PlayerArray)
	{
		const AEvacPlayerState* Player = Cast<AEvacPlayerState>(Each);
		if (IsValid(Player) && Player != Requester->PlayerState && Player->IsReady())
		{
			++ReadyGuests;
		}
	}
	if (!CanStart(GameState->PlayerArray.Num(), ReadyGuests))
	{
		UE_LOG(LogEvac, Log, TEXT("Lobby: start refused, %d players, %d guests ready"), GameState->PlayerArray.Num(),
			ReadyGuests);
		return;
	}
	UE_LOG(LogEvac, Log, TEXT("Lobby: start, %d players"), GameState->PlayerArray.Num());
	World->ServerTravel(UEvacMapSettings::GetGameMap() + TEXT("?listen"));
}
