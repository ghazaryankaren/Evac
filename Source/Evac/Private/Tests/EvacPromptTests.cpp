#include "Interaction/EvacInteractionComponent.h"
#include "Misc/AutomationTest.h"
#include "UI/Game/EvacAboardWait.h"
#include "UI/Game/EvacInteractionViewModel.h"
#include "UI/Game/EvacLeanHintWidget.h"
#include "UI/Game/EvacPromptRules.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacPressWaitTest, "Evac.Interaction.PressWait",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacPressWaitTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("Walking to the thing or taking it: no prompt, however long"),
		FEvacPressWait::IsOver({ .bBusy = true, .bServer = true, .IdleSeconds = 60.f, .PingSeconds = 0.f }));
	TestTrue(TEXT("The host decides itself: nothing to wait for"),
		FEvacPressWait::IsOver({ .bServer = true, .IdleSeconds = 0.f, .PingSeconds = 0.f }));
	TestTrue(TEXT("A guest sees the thing gone: over"),
		FEvacPressWait::IsOver({ .bThingLeft = false, .IdleSeconds = 0.f, .PingSeconds = 0.15f }));
	// A client's press ends on its machine at once, and the server's animation arrives a round trip later.
	TestFalse(TEXT("150 ms of ping: the answer may still be on its way"),
		FEvacPressWait::IsOver({ .IdleSeconds = 0.2f, .PingSeconds = 0.15f }));
	TestTrue(TEXT("Long silent: the server refused, the prompt comes back"),
		FEvacPressWait::IsOver({ .IdleSeconds = 1.f, .PingSeconds = 0.15f }));
	TestTrue(TEXT("The worst connection does not take the prompts away for good"),
		FEvacPressWait::IsOver({ .IdleSeconds = 2.f, .PingSeconds = 30.f }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacAboardWaitTest, "Evac.HUD.HelicopterExit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacAboardWaitTest::RunTest(const FString& Parameters)
{
	FEvacAboardWait Wait;
	Wait.Update(false, 5.0);
	TestFalse(TEXT("Nobody to wait for: no way out offered"), Wait.ShouldOfferExit(100.0));
	Wait.Update(true, 10.0);
	TestFalse(TEXT("Just sat down: not yet"), Wait.ShouldOfferExit(10.0));
	Wait.Update(true, 11.5);
	TestFalse(TEXT("The other one gets in within two seconds: it never shows"), Wait.ShouldOfferExit(11.5));
	Wait.Update(true, 12.1);
	TestTrue(TEXT("Waiting on: it shows"), Wait.ShouldOfferExit(12.1));
	Wait.Update(false, 12.2);
	TestFalse(TEXT("The other one is in: gone before the lift-off"), Wait.ShouldOfferExit(12.2));
	Wait.Update(true, 20.0);
	TestFalse(TEXT("The other one got out again: counted anew"), Wait.ShouldOfferExit(21.0));

	TestTrue(TEXT("A player by the door is about to get in"), FEvacAboardWait::CanComeItself(FEvacAboardWait::EMissing::Player, 600.0));
	TestFalse(TEXT("A player far off may need help"), FEvacAboardWait::CanComeItself(FEvacAboardWait::EMissing::Player, 5000.0));
	TestTrue(TEXT("A bot comes from anywhere"), FEvacAboardWait::CanComeItself(FEvacAboardWait::EMissing::Bot, 5000.0));
	TestFalse(TEXT("The fallen one comes no more, however near"), FEvacAboardWait::CanComeItself(FEvacAboardWait::EMissing::Fallen, 300.0));
	return true;
}

namespace EvacPromptTests
{
	void ExpectSeat(FAutomationTestBase& Test, const TCHAR* What, const FEvacSeatFacts& Facts, const TCHAR* Action, const TCHAR* Refuse)
	{
		const FEvacSeatPrompt Prompt = FEvacPromptRules::Describe(Facts);
		Test.TestEqual(FString::Printf(TEXT("%s: the action"), What), Prompt.Action.ToString(), FString(Action));
		Test.TestEqual(FString::Printf(TEXT("%s: the note"), What), Prompt.Refuse.ToString(), FString(Refuse));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacSeatedPromptTest, "Evac.HUD.SeatedPrompt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacSeatedPromptTest::RunTest(const FString& Parameters)
{
	using EvacPromptTests::ExpectSeat;
	FEvacSeatFacts Facts;
	Facts.ExitAction = INVTEXT("Get out");
	ExpectSeat(*this, TEXT("Too fast, or nobody to wait for"), Facts, TEXT(""), TEXT(""));
	Facts.NoFuelNote = INVTEXT("No fuel");
	ExpectSeat(*this, TEXT("Rolls on with an empty tank"), Facts, TEXT(""), TEXT(""));
	Facts.bExitOffered = true;
	ExpectSeat(*this, TEXT("Stands with an empty tank"), Facts, TEXT("Get out"), TEXT("No fuel"));
	Facts.NoFuelNote = FText::GetEmpty();
	ExpectSeat(*this, TEXT("Slow enough"), Facts, TEXT("Get out"), TEXT(""));
	Facts.Refusal = INVTEXT("No room to get out");
	ExpectSeat(*this, TEXT("The server refused"), Facts, TEXT(""), TEXT("No room to get out"));
	Facts.bExitOffered = false;
	Facts.Refusal = INVTEXT("Stop to get out");
	ExpectSeat(*this, TEXT("Refused at speed"), Facts, TEXT(""), TEXT("Stop to get out"));
	Facts.Refusal = FText::GetEmpty();
	Facts.bExitOffered = true;
	Facts.ExitAction = FText::GetEmpty();
	ExpectSeat(*this, TEXT("A vehicle without words for the way out"), Facts, TEXT(""), TEXT(""));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacPromptLineTest, "Evac.HUD.PromptLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacPromptLineTest::RunTest(const FString& Parameters)
{
	// The test scripts look for exactly this text.
	UEvacInteractionViewModel* Prompt = NewObject<UEvacInteractionViewModel>();
	TestEqual(TEXT("Nothing to do"), Prompt->DescribePrompt().ToString(), FString());
	Prompt->SetKeyText(INVTEXT("E"));
	Prompt->SetActionText(INVTEXT("Open"));
	TestEqual(TEXT("A press"), Prompt->DescribePrompt().ToString(), FString(TEXT("E: Open")));
	Prompt->SetHold(true);
	TestEqual(TEXT("A hold"), Prompt->DescribePrompt().ToString(), FString(TEXT("Hold E: Open")));
	Prompt->SetHold(false);
	Prompt->SetRefuseText(INVTEXT("No fuel"));
	TestEqual(TEXT("With a note"), Prompt->DescribePrompt().ToString(), FString(TEXT("No fuel\nE: Open")));
	Prompt->SetActionText(FText::GetEmpty());
	TestEqual(TEXT("A refusal has no key"), Prompt->DescribePrompt().ToString(), FString(TEXT("No fuel")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacSoftHintTest, "Evac.UI.SoftHint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacSoftHintTest::RunTest(const FString& Parameters)
{
	constexpr float Frame = 0.02f;
	// Runs the hint with that wish for that long, frame by frame, and returns its visibility.
	const auto Run = [](FEvacSoftHint& Hint, FEvacSoftHint::EWish Wish, float Seconds) -> float
	{
		for (float Time = 0.f; Time < Seconds; Time += Frame)
		{
			Hint.Advance(Wish, Frame);
		}
		return Hint.GetOpacity();
	};
	FEvacSoftHint Hint;
	TestEqual(TEXT("Not asked for: nothing"), Run(Hint, FEvacSoftHint::EWish::Stay, 1.f), 0.f);
	const float First = Hint.Advance(FEvacSoftHint::EWish::Show, Frame);
	TestTrue(TEXT("It comes softly"), First > 0.f && First < 0.5f);
	TestEqual(TEXT("and whole"), Run(Hint, FEvacSoftHint::EWish::Show, 0.3f), 1.f);
	TestEqual(TEXT("A short doubt does not dim it"), Run(Hint, FEvacSoftHint::EWish::Stay, 0.2f), 1.f);
	TestEqual(TEXT("A long one takes it off"), Run(Hint, FEvacSoftHint::EWish::Stay, 1.f), 0.f);
	Run(Hint, FEvacSoftHint::EWish::Show, 0.3f);
	const float Leaving = Hint.Advance(FEvacSoftHint::EWish::Leave, Frame);
	TestTrue(TEXT("Out of the aim it starts to go at once, softly"), Leaving < 1.f && Leaving > 0.5f);
	return true;
}

#endif
