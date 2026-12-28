#include "Animation/EvacAnimTypes.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacMotionClipsSpeedTest, "Evac.Animation.MotionClips.SpeedToward",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacMotionClipsSpeedTest::RunTest(const FString& Parameters)
{
	FEvacMotionClips Run;
	Run.Speed = 515.f;
	Run.SideSpeed = 360.f;
	Run.BackSpeed = 309.f;
	TestEqual(TEXT("forward"), Run.GetSpeedToward(0.f), 515.f);
	TestEqual(TEXT("a forward diagonal goes as forward"), Run.GetSpeedToward(-45.f), 515.f);
	TestEqual(TEXT("to the right"), Run.GetSpeedToward(90.f), 360.f);
	TestEqual(TEXT("to the left"), Run.GetSpeedToward(-90.f), 360.f);
	TestEqual(TEXT("a back diagonal goes as back"), Run.GetSpeedToward(135.f), 309.f);
	TestEqual(TEXT("back"), Run.GetSpeedToward(180.f), 309.f);
	const float Between = Run.GetSpeedToward(67.5f);
	TestTrue(TEXT("between forward and the side it is between their speeds"), Between > 360.f && Between < 515.f);

	FEvacMotionClips OneSpeed;
	OneSpeed.Speed = 300.f;
	TestEqual(TEXT("one speed for every way: to the side"), OneSpeed.GetSpeedToward(90.f), 300.f);
	TestEqual(TEXT("one speed for every way: back"), OneSpeed.GetSpeedToward(180.f), 300.f);
	return true;
}

#endif
