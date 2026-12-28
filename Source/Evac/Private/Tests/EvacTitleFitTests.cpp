#include "Misc/AutomationTest.h"
#include "UI/Common/EvacTitleFit.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacTitleFitTest, "Evac.UI.TitleFit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacTitleFitTest::RunTest(const FString& Parameters)
{
	const FEvacTitleFit Short = FEvacTitleFit::Get(590.f, 760.f);
	TestEqual(TEXT("It has room: the designed size"), Short.Size, 1.f);
	TestEqual(TEXT("It has room: not pressed"), Short.Squeeze, 1.f);

	const FEvacTitleFit Little = FEvacTitleFit::Get(800.f, 760.f);
	TestEqual(TEXT("A little too wide: smaller"), Little.Size, 0.95f, 0.001f);
	TestEqual(TEXT("A little too wide: not pressed"), Little.Squeeze, 1.f, 0.001f);

	const FEvacTitleFit Wide = FEvacTitleFit::Get(959.f, 760.f);
	TestEqual(TEXT("Much too wide: no smaller than that"), Wide.Size, FEvacTitleFit::SmallestSize);
	TestEqual(TEXT("Much too wide: pressed to its room"), 959.f * Wide.Size * Wide.Squeeze, 760.f, 0.1f);

	TestEqual(TEXT("Endless: pressed no tighter than can be read"), FEvacTitleFit::Get(9000.f, 760.f).Squeeze, FEvacTitleFit::Tightest);
	TestEqual(TEXT("No room known: left alone"), FEvacTitleFit::Get(959.f, 0.f).Size, 1.f);

	TestTrue(TEXT("Russian"), FEvacTitleFit::HasCyrillic(FString::Chr(0x0418) + TEXT("1")));
	TestFalse(TEXT("English"), FEvacTitleFit::HasCyrillic(TEXT("Evacuated 1")));
	return true;
}

#endif
