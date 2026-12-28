#pragma once

#include "CoreMinimal.h"

enum class EEvacMatchPhase : uint8;
struct FEvacObjectiveStep;

/** Numbers the mission steps for the HUD and keeps the note about a finished one on screen for a moment. */
struct FEvacObjectiveCounter
{
	/** How long the note is shown, s. */
	static constexpr double NoteTime = 2.6;

	/** Returns the number of steps the player sees: the map's own plus the hold and boarding. */
	static int32 GetTotal(const int32 NumSteps);

	/**
	 * Returns the number of the current step, starting at 1.
	 *
	 * @param Index Current step in the map's objectives, or NumSteps if all are done.
	 */
	static int32 GetNumber(const int32 NumSteps, const int32 Index, const EEvacMatchPhase Phase);

	/**
	 * Call for every new step, and once more when the note is over, see GetNoteSecondsLeft. Returns the note about what the
	 * player has just finished, or an empty text. If several steps were finished at once, returns the note of the last one that
	 * has one.
	 */
	const FText& UpdateNote(const TArray<FEvacObjectiveStep>& Steps, const int32 Index, const double Now);

	/** Returns the time until the note goes away, s. 0 if there is no note. */
	double GetNoteSecondsLeft(const double Now) const;

private:
	/** The step at the last UpdateNote call, INDEX_NONE before the first one. */
	int32 SeenIndex = INDEX_NONE;

	FText Note;
	double NoteUntil = 0.0;
};
