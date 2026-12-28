#pragma once

#include "CoreMinimal.h"

/** The prompt for a player sitting in the pickup or the helicopter. */
struct FEvacSeatPrompt
{
	/** What the button does. Empty while there is nothing to press. */
	FText Action;

	/** The note above the action, or on its own. If both are empty, nothing is shown. */
	FText Refuse;
};

/** What that prompt depends on, as known on the player's own machine. */
struct FEvacSeatFacts
{
	/** Why the server has just refused to let the player out. Empty if it did not. */
	FText Refusal;

	FText ExitAction;

	/** Only for the driver of a vehicle with an empty tank. */
	FText NoFuelNote;

	/** The pickup is slow enough, or the helicopter is waiting for somebody who may need help. */
	bool bExitOffered = false;
};

/** Decides what the seated prompt says. Kept apart from the HUD so tests can check it without a world. */
struct FEvacPromptRules
{
	static FEvacSeatPrompt Describe(const FEvacSeatFacts& Facts);
};
