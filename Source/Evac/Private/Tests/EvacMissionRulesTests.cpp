#include "Misc/AutomationTest.h"
#include "UI/Game/EvacMissionRules.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace EvacMissionRulesTests
{
	FEvacMissionTexts MakeTexts()
	{
		FEvacMissionTexts Texts;
		Texts.HoldTimerFormat = INVTEXT("Helicopter in {Seconds}");
		Texts.WaveWarningFormat = INVTEXT("Enemies from the {Direction}");
		Texts.ReturnToPad = INVTEXT("Return to the pad");
		Texts.HoldDone = INVTEXT("The helicopter is here");
		Texts.GetToHelicopter = INVTEXT("Get in");
		Texts.LiftTeammate = INVTEXT("Lift your teammate");
		Texts.WaitForTeammate = INVTEXT("Wait for your teammate");
		Texts.TeammateDown = INVTEXT("Teammate down");
		Texts.Down = INVTEXT("You are down");
		Texts.BeingLifted = INVTEXT("You are being lifted");
		return Texts;
	}

	void Expect(FAutomationTestBase& Test, const TCHAR* What, const FEvacMissionFacts& Facts, const TCHAR* Text, const TCHAR* Warning,
		const EEvacHUDWarning Kind)
	{
		const FEvacHUDMission Mission = FEvacMissionRules::Describe(Facts, MakeTexts());
		Test.TestEqual(FString::Printf(TEXT("%s: the mission"), What), Mission.Text.ToString(), FString(Text));
		Test.TestEqual(FString::Printf(TEXT("%s: the warning"), What), Mission.Warning.ToString(), FString(Warning));
		Test.TestTrue(FString::Printf(TEXT("%s: the look of the warning"), What), Mission.WarningKind == Kind);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacMissionRulesTest, "Evac.HUD.MissionRules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacMissionRulesTest::RunTest(const FString& Parameters)
{
	using EvacMissionRulesTests::Expect;
	FEvacMissionFacts Way;
	Expect(*this, TEXT("A map without objectives"), Way, TEXT(""), TEXT(""), EEvacHUDWarning::None);
	Way.Objective = INVTEXT("Find a vehicle");
	Expect(*this, TEXT("On the way"), Way, TEXT("Find a vehicle"), TEXT(""), EEvacHUDWarning::None);
	Way.bTeammateDown = true;
	Expect(*this, TEXT("The teammate is down"), Way, TEXT("Find a vehicle"), TEXT("Teammate down"), EEvacHUDWarning::TeammateDown);
	Way.bDown = true;
	Expect(*this, TEXT("Both are down"), Way, TEXT("Find a vehicle"), TEXT("You are down"), EEvacHUDWarning::Down);
	Way.bBeingLifted = true;
	Expect(*this, TEXT("Being lifted"), Way, TEXT("Find a vehicle"), TEXT("You are being lifted"), EEvacHUDWarning::BeingLifted);

	FEvacMissionFacts Hold;
	Hold.Phase = EEvacMatchPhase::Hold;
	Hold.Objective = INVTEXT("Find a vehicle");
	Hold.HoldSecondsLeft = 47;
	Expect(*this, TEXT("The hold"), Hold, TEXT("Helicopter in 47"), TEXT(""), EEvacHUDWarning::None);
	Hold.bTeammateDown = true;
	Expect(*this, TEXT("The hold, the teammate is down"), Hold, TEXT("Helicopter in 47"), TEXT("Teammate down"),
		EEvacHUDWarning::TeammateDown);
	Hold.bWaveComes = true;
	Hold.WaveDirection = INVTEXT("north");
	Expect(*this, TEXT("A wave is more urgent than the teammate"), Hold, TEXT("Helicopter in 47"), TEXT("Enemies from the north"),
		EEvacHUDWarning::Wave);
	Hold.bHoldPaused = true;
	Expect(*this, TEXT("An empty pad is more urgent than both"), Hold, TEXT("Helicopter in 47"), TEXT("Return to the pad"),
		EEvacHUDWarning::Teammate);
	Hold.bDown = true;
	Expect(*this, TEXT("Whoever is down is told that before all of these"), Hold, TEXT("Helicopter in 47"), TEXT("You are down"),
		EEvacHUDWarning::Down);

	FEvacMissionFacts Boarding;
	Boarding.Phase = EEvacMatchPhase::Boarding;
	Boarding.bTeammateOutside = true;
	Expect(*this, TEXT("The helicopter waits, nobody is in it"), Boarding, TEXT("The helicopter is here"), TEXT("Get in"),
		EEvacHUDWarning::Teammate);
	Boarding.bAboard = true;
	Expect(*this, TEXT("Aboard, the teammate is not"), Boarding, TEXT("The helicopter is here"), TEXT("Wait for your teammate"),
		EEvacHUDWarning::Teammate);
	Boarding.bFallenHoldsHelicopter = true;
	Boarding.bTeammateDown = true;
	Expect(*this, TEXT("Aboard, the teammate has to be lifted"), Boarding, TEXT("The helicopter is here"), TEXT("Lift your teammate"),
		EEvacHUDWarning::Teammate);
	Boarding.bFallenHoldsHelicopter = false;
	Boarding.bTeammateDown = false;
	Boarding.bTeammateOutside = false;
	Expect(*this, TEXT("Everybody is aboard"), Boarding, TEXT("The helicopter is here"), TEXT(""), EEvacHUDWarning::None);

	for (const EEvacMatchPhase End : { EEvacMatchPhase::Departure, EEvacMatchPhase::Over })
	{
		FEvacMissionFacts Last;
		Last.Phase = End;
		Last.Objective = INVTEXT("Find a vehicle");
		Last.bTeammateDown = true;
		Expect(*this, TEXT("The end of the game"), Last, TEXT(""), TEXT(""), EEvacHUDWarning::None);
	}
	return true;
}

#endif
