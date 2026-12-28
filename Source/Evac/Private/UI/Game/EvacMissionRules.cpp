#include "UI/Game/EvacMissionRules.h"

FEvacHUDMission FEvacMissionRules::Describe(const FEvacMissionFacts& Facts, const FEvacMissionTexts& Texts)
{
	FEvacHUDMission Mission;
	switch (Facts.Phase)
	{
	case EEvacMatchPhase::InProgress:
		Mission.Text = Facts.Objective;
		break;
	case EEvacMatchPhase::Hold:
		DescribeHold(Facts, Texts, Mission);
		break;
	case EEvacMatchPhase::Boarding:
		DescribeBoarding(Facts, Texts, Mission);
		break;
	default:
		// The departure is the last shot of the game and the results follow it, so there is nothing left to do.
		break;
	}

	// Warn about a downed teammate if there is nothing more urgent.
	const bool bGameEnds = Facts.Phase >= EEvacMatchPhase::Departure;
	if (Mission.Warning.IsEmpty() && Facts.bTeammateDown && !bGameEnds)
	{
		Mission.Warning = Texts.TeammateDown;
		Mission.WarningKind = EEvacHUDWarning::TeammateDown;
	}
	// A downed player can only wait, so this replaces any other warning.
	if (Facts.bDown)
	{
		Mission.Warning = Facts.bBeingLifted ? Texts.BeingLifted : Texts.Down;
		Mission.WarningKind = Facts.bBeingLifted ? EEvacHUDWarning::BeingLifted : EEvacHUDWarning::Down;
	}
	return Mission;
}

void FEvacMissionRules::DescribeHold(const FEvacMissionFacts& InFacts, const FEvacMissionTexts& InTexts, FEvacHUDMission& OutMission)
{
	FFormatNamedArguments Arguments;
	Arguments.Add(TEXT("Seconds"), FText::AsNumber(InFacts.HoldSecondsLeft));
	OutMission.Text = FText::Format(InTexts.HoldTimerFormat, Arguments);
	if (InFacts.bHoldPaused)
	{
		OutMission.Warning = InTexts.ReturnToPad;
		OutMission.WarningKind = EEvacHUDWarning::Teammate;
	}
	else if (InFacts.bWaveComes)
	{
		FFormatNamedArguments WaveArguments;
		WaveArguments.Add(TEXT("Direction"), InFacts.WaveDirection);
		OutMission.Warning = FText::Format(InTexts.WaveWarningFormat, WaveArguments);
		OutMission.WarningKind = EEvacHUDWarning::Wave;
	}
}

void FEvacMissionRules::DescribeBoarding(const FEvacMissionFacts& InFacts, const FEvacMissionTexts& InTexts,
	FEvacHUDMission& OutMission)
{
	OutMission.Text = InTexts.HoldDone;
	if (InFacts.bFallenHoldsHelicopter)
	{
		OutMission.Warning = InTexts.LiftTeammate;
	}
	else if (!InFacts.bAboard)
	{
		OutMission.Warning = InTexts.GetToHelicopter;
	}
	else if (InFacts.bTeammateOutside)
	{
		OutMission.Warning = InTexts.WaitForTeammate;
	}
	OutMission.WarningKind = OutMission.Warning.IsEmpty() ? EEvacHUDWarning::None : EEvacHUDWarning::Teammate;
}
