#include "Loading/EvacLoadingProgress.h"
#include "Loading/EvacLoadingStyle.h"
#include "Loading/SEvacRouteMap.h"
#include "Misc/AutomationTest.h"
#include "UI/Game/EvacCompassWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacCompassTest, "Evac.HUD.Compass",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacCompassTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("straight north"), UEvacCompassWidget::GetShownBearing(0.f, 6.f), 0);
	TestEqual(TEXT("a little past the east: still the east"), UEvacCompassWidget::GetShownBearing(94.f, 6.f), 90);
	TestEqual(TEXT("between two points: the degree"), UEvacCompassWidget::GetShownBearing(60.4f, 6.f), 60);
	TestEqual(TEXT("just short of a full turn: the north, not 360"), UEvacCompassWidget::GetShownBearing(357.f, 6.f), 0);
	TestEqual(TEXT("a degree that is no point is its number"), UEvacCompassWidget::GetBearingText(105).ToString(), FString(TEXT("105")));
	TestEqual(TEXT("under nothing it goes round"), UEvacCompassWidget::GetBearingText(-15).ToString(), FString(TEXT("345")));
	TestEqual(TEXT("and over a turn"), UEvacCompassWidget::GetBearingText(375).ToString(), FString(TEXT("15")));
	const FText West = UEvacCompassWidget::GetBearingText(-90);
	TestEqual(TEXT("a point is a word of the table"), *FTextInspector::GetSourceString(West), FString(TEXT("W")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacLoadingProgressTest, "Evac.Menu.LoadingProgress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacLoadingProgressTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("at the start the route is mapped"), FEvacLoadingProgress::GetPhase(0.f), 0);
	TestEqual(TEXT("then the district"), FEvacLoadingProgress::GetPhase(0.5f), 1);
	TestEqual(TEXT("then the squad, up to the very end"), FEvacLoadingProgress::GetPhase(0.999f), 2);
	TestEqual(TEXT("ready only at the whole"), FEvacLoadingProgress::GetPhase(1.f), 3);

	FEvacLoadingProgress Progress;
	Progress.Target = 1.f;
	TestTrue(TEXT("the first look does not jump to the end"), Progress.Advance() < 0.1f);
	const float Before = Progress.GetShown();
	Progress.Target = 0.f;
	TestTrue(TEXT("it never goes back"), Progress.Advance() >= Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacLoadingRouteTest, "Evac.Menu.LoadingRoute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacLoadingRouteTest::RunTest(const FString& Parameters)
{
	// Half the height of a name plate, in layout units.
	constexpr float PlateRoom = 21.f;
	// The progress line, as a fraction of the screen height.
	constexpr float ProgressLine = 0.89f;
	const FVector2f Screens[] = { { 1280.f, 1024.f }, { 1920.f, 1200.f }, { 1920.f, 1080.f }, { 2048.f, 1080.f }, { 2160.f, 1080.f },
		{ 2560.f, 1080.f }, { 3440.f, 1440.f } };
	const FVector2f Design(FEvacLoadingStyle::DesignWidth, FEvacLoadingStyle::DesignHeight);
	const FFloatInterval Places = SEvacRouteMap::GetPlaceHeights();
	for (const FVector2f& Screen : Screens)
	{
		const FString Name = FString::Printf(TEXT("%.0fx%.0f"), Screen.X, Screen.Y);
		const FSlateLayoutTransform Cover = SEvacRouteMap::GetCover(Screen, /*bCentered=*/false);
		const FVector2f Start(Cover.TransformPoint(FVector2f::ZeroVector));
		const FVector2f End(Cover.TransformPoint(Design));
		TestTrue(Name + TEXT(": no gap above or on the left"), Start.X < 0.5f && Start.Y < 0.5f);
		TestTrue(Name + TEXT(": no gap below or on the right"), End.X > Screen.X - 0.5f && End.Y > Screen.Y - 0.5f);
		const float Highest = Cover.TransformPoint(FVector2f(0.f, Places.Min - PlateRoom)).Y;
		const float Lowest = Cover.TransformPoint(FVector2f(0.f, Places.Max + PlateRoom)).Y;
		TestTrue(Name + TEXT(": the highest place is on the screen"), Highest > 0.f);
		TestTrue(Name + TEXT(": the lowest place is above the progress line"), Lowest < Screen.Y * ProgressLine);
		const FVector2f Middle(SEvacRouteMap::GetCover(Screen, /*bCentered=*/true).TransformPoint(Design * 0.5f));
		TestTrue(Name + TEXT(": a picture without the route is centered, as in the main menu"), Middle.Equals(Screen * 0.5f, 0.5f));
	}
	return true;
}

#endif
