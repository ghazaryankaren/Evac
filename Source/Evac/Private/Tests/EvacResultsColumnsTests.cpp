#include "Characters/EvacSurvivorStats.h"
#include "Misc/AutomationTest.h"
#include "UI/Game/EvacResultsColumns.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacResultsColumnsTest, "Evac.HUD.ResultsColumns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacResultsColumnsTest::RunTest(const FString& Parameters)
{
	FEvacSurvivorStats Stats;
	TestEqual(TEXT("Never fired: no accuracy"), FEvacResultsColumns::GetAccuracyPercent(Stats), INDEX_NONE);
	Stats.ShotsFired = 3;
	TestEqual(TEXT("Every shot missed"), FEvacResultsColumns::GetAccuracyPercent(Stats), 0);
	Stats.ShotsHit = 2;
	TestEqual(TEXT("Two of three"), FEvacResultsColumns::GetAccuracyPercent(Stats), 67);

	TArray<FEvacResultsColumn> Columns;
	Columns.SetNum(3);
	Columns[0].Kills = 1;
	Columns[1].Kills = 2;
	Columns[2].Kills = 3;
	Columns[2].bOwn = true;
	FEvacResultsColumns::PutOwnFirst(Columns);
	TestEqual(TEXT("The own column goes first"), Columns[0].Kills, 3);
	TestEqual(TEXT("The others keep their order"), Columns[1].Kills, 1);
	TestEqual(TEXT("The last one too"), Columns[2].Kills, 2);
	TestTrue(TEXT("Nobody, no columns"), FEvacResultsColumns::Make({}, nullptr).IsEmpty());
	return true;
}

#endif
