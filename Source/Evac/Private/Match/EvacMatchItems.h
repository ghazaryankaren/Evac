#pragma once

#include "CoreMinimal.h"

class UWorld;

/** Removes items that the level designer placed but this match does not need. Server only. */
struct FEvacMatchItems
{
	/** Keeps one of the gas cans that the level designer marked as possible spots, picked at random. */
	static void KeepOneGasCan(UWorld* World);

	/** For a host who plays alone with the bot. */
	static void RemoveSecondPlayerThings(UWorld* World);
};
