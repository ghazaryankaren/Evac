#include "EvacGameState.h"
#include "Misc/AutomationTest.h"
#include "Objectives/EvacObjectiveSet.h"
#include "UI/Game/EvacObjectiveCounter.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacObjectiveCounterTest, "Evac.HUD.ObjectiveCounter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacObjectiveCounterTest::RunTest(const FString& Parameters)
{
	TArray<FEvacObjectiveStep> Steps;
	for (const FText& Note : { INVTEXT("Armed"), INVTEXT("Out of the shelter"), FText::GetEmpty(), INVTEXT("Fuel found") })
	{
		Steps.AddDefaulted_GetRef().DoneText = Note;
	}
	const int32 NumSteps = Steps.Num();

	TestEqual(TEXT("The hold and getting aboard count too"), FEvacObjectiveCounter::GetTotal(NumSteps), 6);
	TestEqual(TEXT("The first step"), FEvacObjectiveCounter::GetNumber(NumSteps, 0, EEvacMatchPhase::InProgress), 1);
	TestEqual(TEXT("All steps are done, the radio has not called yet"),
		FEvacObjectiveCounter::GetNumber(NumSteps, NumSteps, EEvacMatchPhase::InProgress), 5);
	TestEqual(TEXT("The hold, whatever was passed over"), FEvacObjectiveCounter::GetNumber(NumSteps, 2, EEvacMatchPhase::Hold), 5);
	TestEqual(TEXT("Getting aboard"), FEvacObjectiveCounter::GetNumber(NumSteps, NumSteps, EEvacMatchPhase::Boarding), 6);
	TestEqual(TEXT("The end keeps the last number"), FEvacObjectiveCounter::GetNumber(NumSteps, NumSteps, EEvacMatchPhase::Over), 6);

	FEvacObjectiveCounter Counter;
	TestTrue(TEXT("Whoever joins late sees no note about the old steps"), Counter.UpdateNote(Steps, 1, 10.0).IsEmpty());
	TestEqual(TEXT("A step is done"), Counter.UpdateNote(Steps, 2, 20.0).ToString(), TEXT("Out of the shelter"));
	TestEqual(TEXT("The note stays for a moment"), Counter.UpdateNote(Steps, 2, 22.0).ToString(), TEXT("Out of the shelter"));
	TestEqual(TEXT("It tells how much longer"), Counter.GetNoteSecondsLeft(22.0), FEvacObjectiveCounter::NoteTime - 2.0);
	TestTrue(TEXT("And goes"), Counter.UpdateNote(Steps, 2, 20.0 + FEvacObjectiveCounter::NoteTime).IsEmpty());
	TestEqual(TEXT("Without a note there is nothing to wait for"), Counter.GetNoteSecondsLeft(22.7), 0.0);
	TestTrue(TEXT("A step without a note"), Counter.UpdateNote(Steps, 3, 30.0).IsEmpty());

	FEvacObjectiveCounter Jump;
	Jump.UpdateNote(Steps, 0, 10.0);
	TestEqual(TEXT("Three steps at once: the last one that has a note"), Jump.UpdateNote(Steps, 3, 11.0).ToString(),
		TEXT("Out of the shelter"));
	TestEqual(TEXT("The next one takes its place at once"), Jump.UpdateNote(Steps, NumSteps, 11.5).ToString(), TEXT("Fuel found"));
	TestTrue(TEXT("The last step has to be done again: no note"), Jump.UpdateNote(Steps, NumSteps - 1, 60.0).IsEmpty());
	TestEqual(TEXT("Done again: its note once more"), Jump.UpdateNote(Steps, NumSteps, 70.0).ToString(), TEXT("Fuel found"));
	return true;
}

#endif
