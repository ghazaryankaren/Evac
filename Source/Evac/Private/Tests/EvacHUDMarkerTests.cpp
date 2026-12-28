#include "Misc/AutomationTest.h"
#include "UI/Game/EvacMarkerPlacement.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacHUDBehindMarkerTest, "Evac.HUD.BehindMarker",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacHUDBehindMarkerTest::RunTest(const FString& Parameters)
{
	// A marker behind the camera stays between the health block (bottom left, ends at 427) and the weapon tiles (bottom right,
	// about 664 from the edge), in HUD units.
	TestEqual(TEXT("1920x1080, straight behind: the middle"), FEvacMarkerPlacement::GetBehindMarkerX(1920, 0.f, 1.f, 1.f), 960.f);
	TestEqual(TEXT("1920x1080, far to the left: past the health block"),
		FEvacMarkerPlacement::GetBehindMarkerX(1920, -1.f, 1.f, 1.f), 480.f);
	TestEqual(TEXT("1920x1080, far to the right: before the weapon"), FEvacMarkerPlacement::GetBehindMarkerX(1920, 1.f, 1.f, 1.f), 1200.f);
	TestTrue(TEXT("A little to the right: right of the middle"), FEvacMarkerPlacement::GetBehindMarkerX(1920, 0.2f, 1.f, 1.f) > 960.f);

	// With the large HUD setting, the health block ends at 480 and the weapons begin at 1167.5. The marker keeps the same gaps.
	constexpr float LargeHUD = 1.15f;
	constexpr float Tolerance = 0.1f;
	TestEqual(TEXT("Large HUD, far to the left: past the health block"),
		FEvacMarkerPlacement::GetBehindMarkerX(1920, -1.f, 1.f, LargeHUD), 532.95f, Tolerance);
	TestEqual(TEXT("Large HUD, far to the right: before the weapon"),
		FEvacMarkerPlacement::GetBehindMarkerX(1920, 1.f, 1.f, LargeHUD), 1111.5f, Tolerance);
	TestEqual(TEXT("Large HUD in a narrow window: the middle"),
		FEvacMarkerPlacement::GetBehindMarkerX(1280, 1.f, 1.f, LargeHUD), 640.f, Tolerance);

	// A taller window (PIE: 2219x2019, the HUD scaled 1.87): the same layout units, so still past the health block.
	constexpr float Scale = 2019.f / 1080.f;
	const float LeftPixels = FEvacMarkerPlacement::GetBehindMarkerX(2219, -1.f, Scale, 1.f);
	TestTrue(*FString::Printf(TEXT("Tall window, far left: past the health block (%.0f px)"), LeftPixels),
		LeftPixels / Scale >= 480.f - 0.5f);
	TestTrue(TEXT("Tall window, far right: left of the far-left limit never"),
		FEvacMarkerPlacement::GetBehindMarkerX(2219, 1.f, Scale, 1.f) >= LeftPixels);

	// A narrow window: with no room between the blocks, the marker stays in the middle.
	TestEqual(TEXT("Narrow window: the middle"), FEvacMarkerPlacement::GetBehindMarkerX(800, -1.f, 1.f, 1.f), 400.f);

	float Last = 0.f;
	for (float Side = -1.f; Side <= 1.f; Side += 0.1f)
	{
		const float X = FEvacMarkerPlacement::GetBehindMarkerX(1920, Side, 1.f, 1.f);
		TestTrue(*FString::Printf(TEXT("Never goes back to the left (side %.1f)"), Side), X >= Last);
		Last = X;
	}
	return true;
}

#endif
