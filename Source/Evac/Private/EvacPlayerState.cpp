#include "EvacPlayerState.h"

#include "Characters/EvacSurvivorDefinition.h"
#include "Evac.h"
#include "Net/UnrealNetwork.h"

void AEvacPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvacPlayerState, ChosenSurvivor);
	DOREPLIFETIME(AEvacPlayerState, bReady);
	DOREPLIFETIME(AEvacPlayerState, bHost);
}

void AEvacPlayerState::SetHost(const bool bInHost)
{
	if (HasAuthority() && bHost != bInHost)
	{
		bHost = bInHost;
		UE_LOG(LogEvac, Log, TEXT("Player %s: %s"), *GetPlayerName(), bHost ? TEXT("hosts the game") : TEXT("is a guest"));
		ForceNetUpdate();
		OnLobbyStateChanged.Broadcast();
	}
}

void AEvacPlayerState::SetChosenSurvivor(const UEvacSurvivorDefinition* Survivor)
{
	if (HasAuthority() && ChosenSurvivor != Survivor)
	{
		ChosenSurvivor = Survivor;
		UE_LOG(LogEvac, Log, TEXT("Player %s: picks %s"), *GetPlayerName(), *GetNameSafe(Survivor));
		ForceNetUpdate();
		OnLobbyStateChanged.Broadcast();
	}
}

void AEvacPlayerState::SetReady(const bool bInReady)
{
	if (HasAuthority() && bReady != bInReady)
	{
		bReady = bInReady;
		UE_LOG(LogEvac, Log, TEXT("Player %s: %s"), *GetPlayerName(), bReady ? TEXT("ready") : TEXT("not ready"));
		ForceNetUpdate();
		OnLobbyStateChanged.Broadcast();
	}
}

void AEvacPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);
	if (AEvacPlayerState* Next = Cast<AEvacPlayerState>(PlayerState))
	{
		Next->ChosenSurvivor = ChosenSurvivor;
		Next->bHost = bHost;
		// Readiness belongs to the lobby and does not carry over.
		Next->bReady = false;
		Next->OnLobbyStateChanged.Broadcast();
	}
}

void AEvacPlayerState::OnRep_PlayerName()
{
	Super::OnRep_PlayerName();
	OnLobbyStateChanged.Broadcast();
}

void AEvacPlayerState::OnRep_LobbyState()
{
	OnLobbyStateChanged.Broadcast();
}
