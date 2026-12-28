#pragma once

#include "CoreMinimal.h"
#include "Settings/EvacUserSettings.h"
#include <atomic>

/**
 * Progress of the loading. The game thread writes it and the thread that draws the screen reads it. During a blocking load those
 * are different threads, so the shared values are atomic.
 */
struct FEvacLoadingProgress
{
	/** Moves the shown progress toward the real one, never back, and returns it. Call once per frame from the thread that draws. */
	float Advance();

	float GetShown() const
	{
		return Shown;
	}

	/** Returns the loading phase at this progress: 0 is the route, 1 the district, 2 the squad, 3 ready. */
	static int32 GetPhase(const float Share);

	/** A longer frame counts as this much, s. */
	static constexpr float LongestStep = 0.1f;

	/** Real progress, 0 to 1. */
	std::atomic<float> Target = 0.f;

	/** The load blocks the game thread and nothing can report progress, so the line creeps on by itself. */
	std::atomic<bool> bBlind = false;

	/** Everything has loaded and the game is waiting for the player. */
	std::atomic<bool> bWaiting = false;

	/** The pipeline states have been compiling long enough for the screen to say so. */
	std::atomic<bool> bLongCompile = false;

	/** The player is using a gamepad, so "Continue" names its button. */
	std::atomic<bool> bGamepad = false;

	std::atomic<EEvacGamepadLabels> GamepadLabels = EEvacGamepadLabels::Xbox;

private:
	/** What the screen shows, 0 to 1. */
	std::atomic<float> Shown = 0.f;

	/** Times of the first and the last call of Advance, in platform seconds. */
	double Started = 0.0;
	double Last = 0.0;
};
