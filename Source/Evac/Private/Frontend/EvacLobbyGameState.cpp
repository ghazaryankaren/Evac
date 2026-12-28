#include "Frontend/EvacLobbyGameState.h"

#include "Characters/EvacSurvivorDefinition.h"
#include "EvacPlayerState.h"
#include "Net/UnrealNetwork.h"

void AEvacLobbyGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvacLobbyGameState, Survivors);
}

const AEvacPlayerState* AEvacLobbyGameState::FindHolder(const UEvacSurvivorDefinition* Survivor) const
{
	if (!IsValid(Survivor))
	{
		// Null would match a player who has not picked yet.
		return nullptr;
	}
	for (const APlayerState* Each : PlayerArray)
	{
		const AEvacPlayerState* Player = Cast<AEvacPlayerState>(Each);
		if (IsValid(Player) && Player->GetChosenSurvivor() == Survivor)
		{
			return Player;
		}
	}
	return nullptr;
}

void AEvacLobbyGameState::AddPlayerState(APlayerState* PlayerState)
{
	Super::AddPlayerState(PlayerState);
	// The engine may add the same player twice.
	AEvacPlayerState* Player = Cast<AEvacPlayerState>(PlayerState);
	if (IsValid(Player) && !Player->OnLobbyStateChanged.IsBoundToObject(this))
	{
		Player->OnLobbyStateChanged.AddUObject(this, &AEvacLobbyGameState::OnPlayerChanged);
	}
	OnLobbyChanged.Broadcast();
}

void AEvacLobbyGameState::RemovePlayerState(APlayerState* PlayerState)
{
	Super::RemovePlayerState(PlayerState);
	if (AEvacPlayerState* Player = Cast<AEvacPlayerState>(PlayerState))
	{
		Player->OnLobbyStateChanged.RemoveAll(this);
	}
	OnLobbyChanged.Broadcast();
}

void AEvacLobbyGameState::OnPlayerChanged()
{
	OnLobbyChanged.Broadcast();
}

void AEvacLobbyGameState::OnRep_Survivors()
{
	OnLobbyChanged.Broadcast();
}
