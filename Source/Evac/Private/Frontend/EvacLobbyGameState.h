#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "EvacLobbyGameState.generated.h"

class AEvacPlayerState;
class UEvacSurvivorDefinition;

/** Replicates the list of survivors to pick from, which only the host's game mode knows. */
UCLASS()
class AEvacLobbyGameState final : public AGameStateBase
{
	GENERATED_BODY()

public:
	const TArray<TObjectPtr<const UEvacSurvivorDefinition>>& GetSurvivors() const
	{
		return Survivors;
	}
	void SetSurvivors(const TArray<TObjectPtr<const UEvacSurvivorDefinition>>& InSurvivors)
	{
		Survivors = InSurvivors;
		OnLobbyChanged.Broadcast();
	}

	/** Returns the player who has picked the survivor, or null if the survivor is free. */
	const AEvacPlayerState* FindHolder(const UEvacSurvivorDefinition* Survivor) const;

	virtual void AddPlayerState(APlayerState* PlayerState) override;
	virtual void RemovePlayerState(APlayerState* PlayerState) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Fires on this machine when the survivor list, the set of players or any player's lobby state changes. */
	FSimpleMulticastDelegate OnLobbyChanged;

private:
	void OnPlayerChanged();

	UFUNCTION()
	void OnRep_Survivors();

	UPROPERTY(ReplicatedUsing = OnRep_Survivors)
	TArray<TObjectPtr<const UEvacSurvivorDefinition>> Survivors;
};
