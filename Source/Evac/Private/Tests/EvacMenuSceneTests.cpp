#include "Frontend/EvacMenuSceneComponent.h"
#include "Misc/AutomationTest.h"
#include "UI/Frontend/EvacSettingRowWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacMenuScenePickLightTest, "Evac.Menu.PickLight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacMenuScenePickLightTest::RunTest(const FString& Parameters)
{
	// The player's own pick is about 1.5 times as bright as a free survivor. The teammate's is brighter than a free one but
	// dimmer than the player's own.
	const float Mine = UEvacMenuSceneComponent::GetPickShare(EEvacSurvivorPick::Mine);
	const float Teammate = UEvacMenuSceneComponent::GetPickShare(EEvacSurvivorPick::Teammate);
	const float Free = UEvacMenuSceneComponent::GetPickShare(EEvacSurvivorPick::Free);
	TestTrue(TEXT("Yours is the brightest"), Mine > Teammate);
	TestTrue(TEXT("The teammate's is brighter than a free one"), Teammate > Free);
	TestTrue(TEXT("Yours is at least 1.5 times a free one"), Mine >= 1.5f * Free);
	TestTrue(TEXT("A free one is not dark"), Free > 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacSettingRowTrackTest, "Evac.Menu.SliderTrack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacSettingRowTrackTest::RunTest(const FString& Parameters)
{
	// A press on the row's name or value must not change anything.
	constexpr float Width = 300.f;
	constexpr float HandleWidth = 20.f;
	constexpr float Slack = 6.f;
	TestFalse(TEXT("The name, left of the track, sets nothing"),
		UEvacSettingRowWidget::GetTrackFraction(-120.f, Width, HandleWidth, Slack).IsSet());
	TestFalse(TEXT("The value, right of the track, sets nothing"),
		UEvacSettingRowWidget::GetTrackFraction(Width + 40.f, Width, HandleWidth, Slack).IsSet());
	TestEqual(TEXT("Just left of the track is the minimum"),
		UEvacSettingRowWidget::GetTrackFraction(-4.f, Width, HandleWidth, Slack).Get(-1.f), 0.f);
	TestEqual(TEXT("Just right of the track is the maximum"),
		UEvacSettingRowWidget::GetTrackFraction(Width + 4.f, Width, HandleWidth, Slack).Get(-1.f), 1.f);
	TestEqual(TEXT("The middle is a half"),
		UEvacSettingRowWidget::GetTrackFraction(Width * 0.5f, Width, HandleWidth, Slack).Get(-1.f), 0.5f, 0.001f);
	// The handle's center lands under the cursor: at a quarter of its travel, the cursor is half a handle plus that quarter in.
	TestEqual(TEXT("The handle lands under the cursor"),
		UEvacSettingRowWidget::GetTrackFraction(HandleWidth * 0.5f + 0.25f * (Width - HandleWidth), Width, HandleWidth, Slack).Get(-1.f),
			0.25f, 0.001f);
	TestTrue(TEXT("While dragging, anywhere counts"),
		UEvacSettingRowWidget::GetTrackFraction(-500.f, Width, HandleWidth, TNumericLimits<float>::Max()).IsSet());
	return true;
}

#endif
