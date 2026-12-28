#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "EvacLobbyGameMode.generated.h"

class AEvacPlayerState;
class APlayerController;
class UEvacSurvivorDefinition;

/**
 * Runs on the host's listen server. The first player to pick a survivor gets them, and the host can start alone, with a bot.
 * Seamless travel carries the players into the game along with their picks, which are stored on their player states.
 */
UCLASS()
class AEvacLobbyGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AEvacLobbyGameMode();

	virtual void BeginPlay() override;
	virtual void PostLogin(APlayerController* NewPlayer) override;

	/** Gives the player the survivor at that index, unless someone else has them. */
	void ChooseSurvivor(AEvacPlayerState* Player, const int32 Index);

	/** Takes everyone into the game if the requester is the host and every other player is ready. */
	void StartGame(APlayerController* Requester);

	/** Returns whether everyone but the host is ready. Players includes the host. */
	static bool CanStart(const int32 Players, const int32 ReadyGuests)
	{
		return Players >= 1 && ReadyGuests >= Players - 1;
	}

private:
	bool IsTakenByAnother(const UEvacSurvivorDefinition* Survivor, const AEvacPlayerState* Player) const;

	/** A joining player gets the first one that is free. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Lobby")
	TArray<TObjectPtr<const UEvacSurvivorDefinition>> Survivors;
};
