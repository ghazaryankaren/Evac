#pragma once

#include "CoreMinimal.h"

/** The rules for going down and for checkpoints, kept apart from the game mode so that tests can check them without a world. */
struct FEvacSurvivalRules
{
	static bool ShouldReturnToCheckpoint(const int32 Survivors, const int32 Fallen)
	{
		return Survivors > 0 && Fallen >= Survivors;
	}
	static bool ShouldReplaceCheckpoint(const bool bHaveCurrent, const int32 CurrentOrder, const int32 NewOrder)
	{
		return !bHaveCurrent || NewOrder >= CurrentOrder;
	}

	/**
	 * Returns who takes the wheel when the survivors come back into the vehicle: the last driver if a player still plays them,
	 * otherwise the first survivor played by a player. The bot never drives. INDEX_NONE when there is no player.
	 *
	 * @param PlayerFlags For each survivor, whether a player plays them.
	 * @param LastDriver INDEX_NONE for no one.
	 */
	static int32 ChooseReturnDriver(const TArray<bool>& PlayerFlags, const int32 LastDriver)
	{
		const bool bLastDriverPlays = PlayerFlags.IsValidIndex(LastDriver) && PlayerFlags[LastDriver];
		return bLastDriverPlays ? LastDriver : PlayerFlags.IndexOfByKey(true);
	}
};
