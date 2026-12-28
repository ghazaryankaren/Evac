#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionScoring.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacInteractionAimAngleTest, "Evac.Interaction.AimAngle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacInteractionAimAngleTest::RunTest(const FString& Parameters)
{
	using namespace UE::Evac::Interaction;

	TestEqual(TEXT("Straight ahead"), GetAimAngle(FVector::ZeroVector, FVector::ForwardVector, FVector(500.f, 0.f, 0.f)), 0.f, 0.01f);
	TestEqual(TEXT("To the side"), GetAimAngle(FVector::ZeroVector, FVector::ForwardVector, FVector(0.f, 300.f, 0.f)), 90.f, 0.01f);
	TestEqual(TEXT("Behind"), GetAimAngle(FVector::ZeroVector, FVector::ForwardVector, FVector(-10.f, 0.f, 0.f)), 180.f, 0.01f);
	TestEqual(TEXT("45 degrees up"), GetAimAngle(FVector::ZeroVector, FVector::ForwardVector, FVector(100.f, 0.f, 100.f)), 45.f, 0.01f);
	// Target at the view point: there is no direction, and the result must not be NaN.
	TestEqual(TEXT("Same point"), GetAimAngle(FVector(5.f), FVector::ForwardVector, FVector(5.f)), 0.f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacInteractionWayRoundTest, "Evac.Interaction.WayRound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacInteractionWayRoundTest::RunTest(const FString& Parameters)
{
	// The trolley: pushed from +X, 58 cm from its handle, 2.2 m of load behind it, 80 cm wide.
	const auto FindWay = [](double X, double Y)
	{
		return UEvacInteractableComponent::FindWayRound(FVector2D(X, Y), 58.f, 90.f);
	};
	TestEqual(TEXT("Before the handle: straight there"), FindWay(120.0, 30.0).Num(), 0);
	const TArray<FVector2D> Side = FindWay(-100.0, 95.0);
	TestEqual(TEXT("At its side: one corner"), Side.Num(), 1);
	TestTrue(TEXT("The corner is level with the spot and clear of the load"),
		Side.Num() == 1 && Side[0].Equals(FVector2D(58.0, 95.0), 0.01));
	const TArray<FVector2D> Behind = FindWay(-220.0, -20.0);
	TestEqual(TEXT("Behind it: out to the side, then round"), Behind.Num(), 2);
	TestTrue(TEXT("Out to the side it stands on"),
		Behind.Num() == 2 && Behind[0].Equals(FVector2D(-220.0, -90.0), 0.01) && Behind[1].Equals(FVector2D(58.0, -90.0), 0.01));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacInteractionChooseTargetTest, "Evac.Interaction.ChooseTarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacInteractionChooseTargetTest::RunTest(const FString& Parameters)
{
	using namespace UE::Evac::Interaction;
	constexpr float Threshold = 8.f;

	TestEqual(TEXT("Nothing to choose"), ChooseTarget(TConstArrayView<float>(), INDEX_NONE, Threshold), INDEX_NONE);
	TestEqual(TEXT("Closest to the view"), ChooseTarget({20.f, 5.f, 12.f}, INDEX_NONE, Threshold), 1);

	// Current target 12 degrees off, another one 6: the difference is below the threshold, so keep the current one.
	TestEqual(TEXT("Keeps current on a small difference"), ChooseTarget({12.f, 6.f}, 0, Threshold), 0);

	// Current target 30 degrees off, another one 3: a clear winner, switch.
	TestEqual(TEXT("Switches on a clear winner"), ChooseTarget({30.f, 3.f}, 0, Threshold), 1);

	// Current index no longer in the list (out of range or hidden): just pick the best.
	TestEqual(TEXT("Stale current index"), ChooseTarget({9.f, 4.f}, 5, Threshold), 1);
	return true;
}

#endif
