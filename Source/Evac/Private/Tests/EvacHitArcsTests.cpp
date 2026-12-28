#include "Misc/AutomationTest.h"
#include "UI/Game/EvacHitMarks.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacHitAngleTest, "Evac.HUD.HitAngle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacHitAngleTest::RunTest(const FString& Parameters)
{
	const FVector Body(1000.f, 2000.f, 100.f);
	TestEqual(TEXT("From ahead: the top"), FEvacHitMarks::GetAngle(Body + FVector(500.f, 0.f, 0.f), Body, 0.f), 0.f, 0.01f);
	TestEqual(TEXT("From the right: a quarter clockwise"),
		FEvacHitMarks::GetAngle(Body + FVector(0.f, 500.f, 0.f), Body, 0.f), 90.f, 0.01f);
	TestEqual(TEXT("From the left"), FEvacHitMarks::GetAngle(Body + FVector(0.f, -500.f, 0.f), Body, 0.f), -90.f, 0.01f);
	TestEqual(TEXT("From behind: the bottom"),
		FMath::Abs(FEvacHitMarks::GetAngle(Body + FVector(-120.f, 0.f, 0.f), Body, 0.f)), 180.f, 0.01f);
	TestEqual(TEXT("The camera turned to it: the top again"),
		FEvacHitMarks::GetAngle(Body + FVector(0.f, 500.f, 0.f), Body, 90.f), 0.f, 0.01f);
	TestEqual(TEXT("A view past a full turn is the same view"),
		FEvacHitMarks::GetAngle(Body + FVector(0.f, 500.f, 0.f), Body, 360.f), 90.f, 0.01f);
	TestEqual(TEXT("From a roof over the right side: to the right, not up"),
		FEvacHitMarks::GetAngle(Body + FVector(0.f, 300.f, 2000.f), Body, 0.f), 90.f, 0.01f);
	TestEqual(TEXT("From the very place: no way to point, the top"), FEvacHitMarks::GetAngle(Body, Body, 45.f), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacHitMarksTest, "Evac.HUD.HitMarks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacHitMarksTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Just hit: whole"), FEvacHitMarks::GetStrength(0.f), 1.f);
	TestEqual(TEXT("Still whole"), FEvacHitMarks::GetStrength(FEvacHitMarks::WholeTime), 1.f);
	TestEqual(TEXT("Gone at the end"), FEvacHitMarks::GetStrength(FEvacHitMarks::LifeTime), 0.f);

	const FVector Body = FVector::ZeroVector;
	const auto At = [](float Degrees)
	{
		return FRotator(0.f, Degrees, 0.f).Vector() * 1500.f;
	};
	FEvacHitMarks Marks;
	TArray<FEvacHitArc> Arcs;
	Marks.Note(At(0.f), Body, 10.0);
	Marks.Note(At(10.f), Body, 11.0);
	TestEqual(TEXT("The same way again: one arc"), Marks.Num(), 1);
	Marks.GetArcs(Body, 0.f, 11.8, Arcs);
	if (TestEqual(TEXT("It goes on past the first hit's time"), Arcs.Num(), 1))
	{
		TestEqual(TEXT("and stands where the last hit came from"), Arcs[0].Angle, 10.f, 0.01f);
		TestEqual(TEXT("whole"), Arcs[0].Strength, 1.f);
	}
	TestTrue(TEXT("Hit from about there a moment ago"), Marks.HasFrom(At(-10.f), Body, 10.9));
	TestFalse(TEXT("but not since then"), Marks.HasFrom(At(-10.f), Body, 11.0));
	TestFalse(TEXT("and not from another way"), Marks.HasFrom(At(40.f), Body, 10.9));
	Marks.Note(At(90.f), Body, 11.8);
	TestEqual(TEXT("Another way: another arc"), Marks.Num(), 2);
	Marks.GetArcs(Body, 0.f, 12.6, Arcs);
	TestEqual(TEXT("The older one has gone out"), Arcs.Num(), 1);

	Marks.Reset();
	for (int32 Index = 0; Index < 6; ++Index)
	{
		Marks.Note(At(Index * 60.f), Body, 20.0 + 0.1 * Index);
	}
	Marks.GetArcs(Body, 0.f, 20.5, Arcs);
	TestEqual(TEXT("From all round: no more than the limit"), Arcs.Num(), FEvacHitMarks::MostMarks);
	TestTrue(TEXT("and the first way gave up its place"), !Arcs.ContainsByPredicate([](const FEvacHitArc& Arc)
	{
		return FMath::IsNearlyZero(Arc.Angle, 1.f);
	}));
	TestTrue(TEXT("the last one is among them"), Arcs.ContainsByPredicate([](const FEvacHitArc& Arc)
	{
		return FMath::IsNearlyEqual(Arc.Angle, -60.f, 1.f);
	}));

	// The player has turned around since: the arc stays on the shooter.
	Marks.Reset();
	Marks.Note(At(0.f), Body, 30.0);
	Marks.GetArcs(Body, 90.f, 30.1, Arcs);
	TestEqual(TEXT("Turned to the right, the shooter is to the left"), Arcs.Num() == 1 ? Arcs[0].Angle : 0.f, -90.f, 0.01f);
	return true;
}

#endif
