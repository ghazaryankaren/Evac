#pragma once

#include "CoreMinimal.h"

class UEvacHUDStandIn;

/** The states of the HUD that tests compare with reference pictures. */
struct FEvacHUDReferences
{
	/**
	 * Writes the state of one picture: shelter, fight, drive, hold, teammate or down. Returns false for any other word, leaving
	 * StandIn unchanged, or if StandIn is null.
	 */
	static bool TryWrite(const FString& Name, UEvacHUDStandIn* StandIn);
};
