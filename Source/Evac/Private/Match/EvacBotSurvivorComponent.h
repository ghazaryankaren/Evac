#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "EvacBotSurvivorComponent.generated.h"

class AEvacGameMode;
class AEvacSurvivorCharacter;
class APlayerController;

/**
 * Lets the bot play the second survivor while there is no second player: when the host is alone, and after a player has left. A
 * player who joins gets that survivor, so there are never more than two.
 */
UCLASS(ClassGroup = (Evac))
class UEvacBotSurvivorComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	/** The bot joins BotJoinDelay later if the host is still alone. Does nothing without bot data. */
	void StartJoinTimer();

	/** Whether the bot can take over the survivor of a player who leaves. False for null, for an enemy and without bot data. */
	bool CanBotTakeOver(const AEvacSurvivorCharacter* Survivor) const;

	/** Lets the bot play a survivor whose player has already released them. Does nothing when CanBotTakeOver is false. */
	void TakeOverByBot(AEvacSurvivorCharacter* Survivor);

	/**
	 * Gives the bot's survivor as is to a player without a pawn, and the bot leaves. A seat is kept only in a vehicle that is too
	 * fast to get out of. Returns false when the player has a pawn or no bot plays.
	 */
	bool HandOverToPlayer(APlayerController* Player);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Never null: only the game mode has this component. */
	AEvacGameMode* GetGameMode() const;

	/** Spawns the bot with a survivor that no one plays, if the host is alone. Waits while someone is still joining or loading. */
	void SpawnBotIfAlone();

	/** Returns a player start where no one stands, or a spot next to the first survivor. */
	FTransform FindBotStart(const TArray<AEvacSurvivorCharacter*>& Survivors) const;

	AEvacSurvivorCharacter* FindBotSurvivor() const;

	/** How long after the start the bot joins a host who is still alone. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Bot", meta = (ClampMin = "0", Units = "s"))
	float BotJoinDelay = 3.f;

	/** Runs SpawnBotIfAlone. */
	FTimerHandle BotTimerHandle;
};
