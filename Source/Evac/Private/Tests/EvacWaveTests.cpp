#include "Misc/AutomationTest.h"
#include "Waves/EvacHoldPoint.h"
#include "Waves/EvacWaveSet.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacWaveSplitTest, "Evac.Waves.SplitAcrossPoints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacWaveSplitTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Seven enemies on three points: 3, 2, 2"), FEvacWaveRules::SplitAcrossPoints(7, 3), TArray<int32>({ 3, 2, 2 }));
	TestEqual(TEXT("Even: 2, 2"), FEvacWaveRules::SplitAcrossPoints(4, 2), TArray<int32>({ 2, 2 }));
	TestEqual(TEXT("Fewer enemies than points: 1, 0, 0"), FEvacWaveRules::SplitAcrossPoints(1, 3), TArray<int32>({ 1, 0, 0 }));
	TestEqual(TEXT("No points: nothing"), FEvacWaveRules::SplitAcrossPoints(5, 0).Num(), 0);

	FEvacWave Wave;
	Wave.Groups.Add({ nullptr, 3 });
	TestEqual(TEXT("A group with no enemy type counts for nothing"), FEvacWaveRules::CountEnemies(Wave), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacWaveSpotsTest, "Evac.Waves.SpotsOutOfSight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacWaveSpotsTest::RunTest(const FString& Parameters)
{
	using FSpot = FEvacWaveRules::FSpot;
	const auto Make = [](double Name, bool bSeen, float PlayerDistance, float PointDistance)
	{
		return FSpot{ FVector(Name, 0.0, 0.0), bSeen, PlayerDistance, PointDistance };
	};
	TArray<FSpot> Spots = { Make(1, true, 1800.f, 0.f), Make(2, false, 2600.f, 900.f), Make(3, false, 900.f, 300.f), Make(4, true,
		4000.f, 1400.f),
		Make(5, false, 1700.f, 400.f), Make(6, false, 1200.f, 1300.f) };
	FEvacWaveRules::SortSpots(Spots, 1500.f);
	TArray<int32> Order;
	for (const FSpot& Spot : Spots)
	{
		Order.Add(FMath::RoundToInt(Spot.Location.X));
	}
	TestEqual(TEXT("Hidden and far enough by the way to the point, hidden but near, seen: the farthest first"),
		Order, TArray<int32>({ 5, 2, 6, 3, 4, 1 }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacHoldClockTest, "Evac.Waves.HoldClock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacHoldClockTest::RunTest(const FString& Parameters)
{
	constexpr float Approach = 25.f;
	TestTrue(TEXT("Somebody holds the pad: the clock runs"), FEvacHoldRules::ShouldClockRun(true, 60.f, Approach));
	TestFalse(TEXT("The pad is empty: it stands"), FEvacHoldRules::ShouldClockRun(false, 60.f, Approach));
	TestFalse(TEXT("The hold can still be lost"), FEvacHoldRules::IsLandingCertain(60.f, Approach));
	TestTrue(TEXT("The helicopter comes into sight: it lands even on an empty pad"),
		FEvacHoldRules::ShouldClockRun(false, Approach, Approach));
	TestTrue(TEXT("The same later on the way in"), FEvacHoldRules::ShouldClockRun(false, 10.f, Approach));
	TestTrue(TEXT("Nothing is lost from then on"), FEvacHoldRules::IsLandingCertain(Approach, Approach));

	constexpr float NoHelicopter = 0.f;
	TestFalse(TEXT("No helicopter on the map: an empty pad stops the clock in the last second too"),
		FEvacHoldRules::ShouldClockRun(false, 1.f, NoHelicopter));
	TestTrue(TEXT("The time is up"), FEvacHoldRules::IsLandingCertain(0.f, NoHelicopter));
	return true;
}

#endif
