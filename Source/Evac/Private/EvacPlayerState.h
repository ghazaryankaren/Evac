#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "EvacPlayerState.generated.h"

class UEvacSurvivorDefinition;

/**
 * What every machine knows about a player from the lobby on: which survivor they picked, whether they are ready and whether they
 * are the host. The pick carries over into the match, where the game mode gives them that survivor.
 */
UCLASS()
class AEvacPlayerState final : public APlayerState
{
	GENERATED_BODY()

public:
	/** Returns the survivor picked in the lobby, null before a pick. */
	UFUNCTION(BlueprintPure, Category = "Evac|Lobby")
	const UEvacSurvivorDefinition* GetChosenSurvivor() const
	{
		return ChosenSurvivor;
	}

	/** Stores the pick; null clears it. Does nothing on clients. */
	void SetChosenSurvivor(const UEvacSurvivorDefinition* Survivor);

	/** Whether the player is ready to start. Used only in the lobby. */
	UFUNCTION(BlueprintPure, Category = "Evac|Lobby")
	bool IsReady() const
	{
		return bReady;
	}

	/** Does nothing on clients. */
	void SetReady(const bool bInReady);

	bool IsHost() const
	{
		return bHost;
	}

	/** Does nothing on clients. */
	void SetHost(const bool bInHost);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void CopyProperties(APlayerState* PlayerState) override;
	virtual void OnRep_PlayerName() override;

	/** Broadcast on this machine when something that the lobby shows about the player changes. */
	FSimpleMulticastDelegate OnLobbyStateChanged;

private:
	UFUNCTION()
	void OnRep_LobbyState();

	UPROPERTY(ReplicatedUsing = OnRep_LobbyState)
	TObjectPtr<const UEvacSurvivorDefinition> ChosenSurvivor;

	UPROPERTY(ReplicatedUsing = OnRep_LobbyState)
	bool bReady = false;

	UPROPERTY(ReplicatedUsing = OnRep_LobbyState)
	bool bHost = false;
};
