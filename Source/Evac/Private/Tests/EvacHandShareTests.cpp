#include "Animation/EvacBodyAnimGatherer.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacHandShareTest, "Evac.Animation.Hands.Share",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacHandShareTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("nobody needs the hand"), FEvacBodyAnimGatherer::ShareHand(0.f, 0.f).Alpha, 0.f);
	const FEvacBodyAnimGatherer::FHandShare Gun = FEvacBodyAnimGatherer::ShareHand(0.4f, 0.f);
	TestEqual(TEXT("a gun before a wall takes it as far as it is raised"), Gun.Alpha, 0.4f);
	TestEqual(TEXT("and keeps it"), Gun.ToObject, 0.f);
	const FEvacBodyAnimGatherer::FHandShare Object = FEvacBodyAnimGatherer::ShareHand(0.f, 0.3f);
	TestEqual(TEXT("without a gun the object takes it as far as the hand has moved"), Object.Alpha, 0.3f);
	TestEqual(TEXT("and there is nothing to come from"), Object.ToObject, 1.f);

	// The first frame of a push from a raised gun.
	const FEvacBodyAnimGatherer::FHandShare Begun = FEvacBodyAnimGatherer::ShareHand(1.f, 0.05f);
	TestEqual(TEXT("the hand is not let go between the gun and the object"), Begun.Alpha, 1.f);
	TestEqual(TEXT("and leaves the gun gradually"), Begun.ToObject, 0.05f);
	return true;
}

#endif
