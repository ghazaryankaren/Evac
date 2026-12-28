#pragma once

#include "CoreMinimal.h"
#include "EvacGameState.h"
#include "UI/Game/EvacObjectiveViewModel.h"

/** What the HUD tells the player to do, and what is urgent. */
struct FEvacHUDMission
{
	FText Text;

	/** The warning below Text, or empty. */
	FText Warning;

	/** What the warning is about. Decides its look. */
	EEvacHUDWarning WarningKind = EEvacHUDWarning::None;
};

/** Texts that do not come from the map's objectives. */
struct FEvacMissionTexts
{
	/** Takes {Seconds}. */
	FText HoldTimerFormat;

	/** Takes {Direction}. */
	FText WaveWarningFormat;

	FText ReturnToPad;
	FText HoldDone;
	FText GetToHelicopter;
	FText LiftTeammate;
	FText WaitForTeammate;
	FText TeammateDown;
	FText Down;
	FText BeingLifted;
};

/** What one player's mission depends on, as known on their own machine. */
struct FEvacMissionFacts
{
	EEvacMatchPhase Phase = EEvacMatchPhase::InProgress;

	/** Text of the current objective. Empty on a map without objectives. */
	FText Objective;

	/** Only for Hold. */
	int32 HoldSecondsLeft = 0;
	bool bHoldPaused = false;
	bool bWaveComes = false;
	FText WaveDirection;

	/** Only for Boarding: whether the player is where the helicopter picks them up, and whether a teammate is not. */
	bool bAboard = false;
	bool bTeammateOutside = false;

	/** Only for Boarding: a downed teammate has to be revived before the helicopter leaves. */
	bool bFallenHoldsHelicopter = false;

	bool bTeammateDown = false;
	bool bDown = false;

	/** Only with bDown. */
	bool bBeingLifted = false;
};

/** Decides what the HUD tells the player. Kept apart from the HUD so tests can check it without a world. */
struct FEvacMissionRules
{
	static FEvacHUDMission Describe(const FEvacMissionFacts& Facts, const FEvacMissionTexts& Texts);

private:
	static void DescribeHold(const FEvacMissionFacts& InFacts, const FEvacMissionTexts& InTexts, FEvacHUDMission& OutMission);
	static void DescribeBoarding(const FEvacMissionFacts& InFacts, const FEvacMissionTexts& InTexts, FEvacHUDMission& OutMission);
};
