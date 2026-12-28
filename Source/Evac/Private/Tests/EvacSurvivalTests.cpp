#include "Match/EvacSurvivalRules.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacSurvivalCheckpointTest, "Evac.Survival.Checkpoint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacSurvivalCheckpointTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("One of two down: the other lifts them"), FEvacSurvivalRules::ShouldReturnToCheckpoint(2, 1));
	TestTrue(TEXT("Both down: back to the checkpoint"), FEvacSurvivalRules::ShouldReturnToCheckpoint(2, 2));
	TestTrue(TEXT("Alone with nobody to lift: back at once"), FEvacSurvivalRules::ShouldReturnToCheckpoint(1, 1));
	TestFalse(TEXT("No survivors at all: nothing to do"), FEvacSurvivalRules::ShouldReturnToCheckpoint(0, 0));

	TestTrue(TEXT("The first checkpoint reached counts"), FEvacSurvivalRules::ShouldReplaceCheckpoint(false, 0, 1));
	TestTrue(TEXT("A later one replaces it"), FEvacSurvivalRules::ShouldReplaceCheckpoint(true, 1, 2));
	TestFalse(TEXT("Walking back through an earlier one does not"), FEvacSurvivalRules::ShouldReplaceCheckpoint(true, 2, 1));
	return true;
}

#endif
