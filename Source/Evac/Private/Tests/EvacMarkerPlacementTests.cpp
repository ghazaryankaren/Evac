#include "Interaction/EvacInteractableComponent.h"
#include "Misc/AutomationTest.h"
#include "Tests/EvacTestWorld.h"
#include "UI/Game/EvacMarkerPlacement.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacHUDMarkerKeepsClearTest, "Evac.HUD.MarkerKeepsClear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacHUDMarkerKeepsClearTest::RunTest(const FString& Parameters)
{
	// The HUD blocks in a 1920x1080 window, as in the reference pictures.
	const FBox2D Mission(FVector2D(74.0, 69.0), FVector2D(493.0, 136.0));
	const FBox2D MissionWithWarning(FVector2D(74.0, 69.0), FVector2D(493.0, 187.0));
	const FBox2D Compass(FVector2D(701.0, 50.0), FVector2D(1219.0, 100.0));
	const FBox2D Timer(FVector2D(790.0, 114.0), FVector2D(1130.0, 180.0));
	const FBox2D Squad(FVector2D(74.0, 854.0), FVector2D(427.0, 1011.0));
	const FBox2D Gear(FVector2D(1216.0, 830.0), FVector2D(1846.0, 1015.0));
	const FVector2D Size(66.0, 108.0);
	constexpr double ScreenHeight = 1080.0;
	const TArray<FBox2D> Blocks = { Mission, Compass, Squad, Gear };
	const auto GetY = [&Size, &Blocks](const double X, const double Y) -> double
	{
		return FEvacMarkerPlacement::KeepClear(FVector2D(X, Y), Size, Blocks, ScreenHeight).Y;
	};

	TestEqual(TEXT("Over the objective: below its text"), GetY(215.0, 130.0), 252.0);
	TestEqual(TEXT("Over the compass: below its numbers"), GetY(960.0, 130.0), 216.0);
	TestEqual(TEXT("Over the health: above both survivors"), GetY(310.0, 1036.0), 846.0);
	TestEqual(TEXT("At the left edge, beside the portrait: above it"), GetY(44.0, 1036.0), 846.0);
	TestEqual(TEXT("Over the weapons: above them"), GetY(1500.0, 1036.0), 822.0);
	TestEqual(TEXT("Between the blocks at the bottom: stays"), GetY(820.0, 1036.0), 1036.0);
	TestEqual(TEXT("Under the objective, already clear: stays"), GetY(215.0, 400.0), 400.0);
	TestEqual(TEXT("The middle of the screen: stays"), GetY(960.0, 540.0), 540.0);

	// The warning and the timer come and go, so the marker follows the blocks as they are now.
	const TArray<FBox2D> InWave = { MissionWithWarning, Compass, Timer };
	TestEqual(TEXT("The objective with a warning: below the warning"),
		FEvacMarkerPlacement::KeepClear(FVector2D(215.0, 130.0), Size, InWave, ScreenHeight).Y, 303.0);
	TestEqual(TEXT("The timer under the compass: below the timer"),
		FEvacMarkerPlacement::KeepClear(FVector2D(960.0, 130.0), Size, InWave, ScreenHeight).Y, 296.0);

	const TArray<FBox2D> Hidden = { FBox2D(ForceInit) };
	TestEqual(TEXT("A hidden block does not count"),
		FEvacMarkerPlacement::KeepClear(FVector2D(215.0, 130.0), Size, Hidden, ScreenHeight).Y, 130.0);

	// As the marker slides along an edge of the screen, it moves past the blocks and never jumps.
	constexpr double LargestStep = 5.0;
	for (const double Edge : { 130.0, 1036.0 })
	{
		double Last = GetY(0.0, Edge);
		for (double X = 1.0; X <= 1920.0; X += 1.0)
		{
			const double Now = GetY(X, Edge);
			if (FMath::Abs(Now - Last) > LargestStep)
			{
				AddError(FString::Printf(TEXT("Jumps at %.0f, %.0f: from %.1f to %.1f"), X, Edge, Last, Now));
			}
			Last = Now;
		}
	}
	return true;
}

namespace EvacMarkerPlacementTests
{
	UEvacInteractableComponent* AddSpot(AActor* Owner, const FVector& Offset)
	{
		UEvacInteractableComponent* Spot = NewObject<UEvacInteractableComponent>(Owner);
		Spot->SetupAttachment(Owner->GetRootComponent());
		Spot->SetRelativeLocation(Offset);
		Spot->RegisterComponent();
		return Spot;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacHUDMarkerPlacementTest, "Evac.HUD.MarkerPlacement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEvacHUDMarkerPlacementTest::RunTest(const FString& Parameters)
{
	using FSpots = TInlineComponentArray<UEvacInteractableComponent*>;
	const FEvacTestWorld Test;

	// An object with collision: above the top of its bounds, no matter what spots it has.
	const UBoxComponent* Box = Test.AddBox(FVector(1000.f, 0.f, 200.f), TEXT("BlockAll"));
	AActor* Thing = Box->GetOwner();
	const FBox Bounds = Thing->GetComponentsBoundingBox(/*bNonColliding=*/ false);
	TestEqual(TEXT("Over the top of a thing"), FEvacMarkerPlacement::GetPlaceOver(Thing, Bounds, nullptr), FVector(1000.0, 0.0, 440.0));
	TestEqual(TEXT("Without spots the nearest point of the bounds counts"),
		FEvacMarkerPlacement::GetDistanceToReach(Thing, FVector::ZeroVector, Bounds, nullptr, FSpots(Thing)), 950.f);

	UEvacInteractableComponent* Near = EvacMarkerPlacementTests::AddSpot(Thing, FVector(-300.f, 0.f, 0.f));
	const UEvacInteractableComponent* Far = EvacMarkerPlacementTests::AddSpot(Thing, FVector(500.f, 0.f, -150.f));
	TestEqual(TEXT("With spots the nearest one counts, on the ground plane"),
		FEvacMarkerPlacement::GetDistanceToReach(Thing, FVector::ZeroVector, Bounds, nullptr, FSpots(Thing)), 700.f);
	TestEqual(TEXT("The fuel cap alone counts for a gas can"),
		FEvacMarkerPlacement::GetDistanceToReach(Thing, FVector::ZeroVector, Bounds, Far, FSpots(Thing)), 1500.f);
	TestEqual(TEXT("Close over the fuel cap"), FEvacMarkerPlacement::GetPlaceOver(Thing, Bounds, Far), FVector(1500.0, 0.0, 72.0));
	TestEqual(TEXT("The spot of a thing with collision does not move its marker"),
		FEvacMarkerPlacement::GetPlaceOver(Thing, Bounds, nullptr), FVector(1000.0, 0.0, 440.0));

	Near->SetMarkedAtSpot(true);
	TestEqual(TEXT("A thing used at one spot: over that spot"), FEvacMarkerPlacement::GetPlaceOver(Thing, Bounds, nullptr),
		Near->GetComponentLocation() + FVector(0.0, 0.0, 60.0));
	Near->SetMarkedAtSpot(false);

	// A very tall object: the marker stays where it can be seen from the ground.
	const FBox Tower(FVector(-50.0, -50.0, 0.0), FVector(50.0, 50.0, 2000.0));
	TestEqual(TEXT("Not over the top of a tower"), FEvacMarkerPlacement::GetPlaceOver(Thing, Tower, nullptr), FVector(0.0, 0.0, 1340.0));

	// Without collision the bounds are empty, and their center would be the world origin.
	const FBox NoBounds(ForceInit);
	TestEqual(TEXT("A thing without collision: over its spot"), FEvacMarkerPlacement::GetPlaceOver(Thing, NoBounds, nullptr),
		Near->GetComponentLocation() + FVector(0.0, 0.0, 60.0));
	const AActor* Bare = Test.AddBox(FVector(0.f, 700.f, 0.f), TEXT("NoCollision"))->GetOwner();
	TestEqual(TEXT("Without collision and spots: over the actor"), FEvacMarkerPlacement::GetPlaceOver(Bare, NoBounds, nullptr),
		FVector(0.0, 700.0, 100.0));
	TestEqual(TEXT("And its own place counts for the distance"),
		FEvacMarkerPlacement::GetDistanceToReach(Bare, FVector::ZeroVector, NoBounds, nullptr, FSpots(Bare)), 700.f);

	TestEqual(TEXT("A distance reads in whole meters"), FEvacMarkerPlacement::ToMeters(1260.0), 13);
	return true;
}

#endif
