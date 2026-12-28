#pragma once

#include "CoreMinimal.h"
#include "Engine/Texture2D.h"

class AEvacSurvivorCharacter;
struct FEvacSurvivorStats;

/** One participant of the match, as the HUD passes it to the results screen. */
struct FEvacResultsColumn
{
	/** The survivor's name and who played them. PlayerName is empty for the bot. */
	FText SurvivorName;
	FText PlayerName;
	bool bBot = false;

	/** Whether this is the player the screen belongs to. */
	bool bOwn = false;

	/** Enemies killed, teammates revived, times down. */
	int32 Kills = 0;
	int32 Lifts = 0;
	int32 Falls = 0;

	/** In percent; INDEX_NONE for a survivor who never fired. */
	int32 Accuracy = INDEX_NONE;

	/** Weak: the survivor's definition keeps the picture loaded. */
	TWeakObjectPtr<UTexture2D> Portrait;
};

/** Makes the columns of the results screen. */
struct FEvacResultsColumns
{
	/**
	 * Returns a column for every survivor, the player's own first.
	 *
	 * @param Own The survivor of the player the screen belongs to.
	 */
	static TArray<FEvacResultsColumn> Make(const TArray<AEvacSurvivorCharacter*>& Survivors, const AEvacSurvivorCharacter* Own);

	/** Returns the accuracy in percent, or INDEX_NONE if the survivor never fired: 0 would look as if every shot had missed. */
	static int32 GetAccuracyPercent(const FEvacSurvivorStats& Stats);

	/** Puts the player's own column first. The others keep their order. */
	static void PutOwnFirst(TArray<FEvacResultsColumn>& Columns);

private:
	static FEvacResultsColumn MakeColumn(const AEvacSurvivorCharacter* Survivor, const AEvacSurvivorCharacter* Own);
};
