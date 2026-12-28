#include "Combat/EvacMeleeComboDefinition.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacMeleeComboWindowTest, "Evac.Combat.Melee.ComboWindow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacMeleeComboWindowTest::RunTest(const FString& Parameters)
{
	FEvacMeleeHit Hit;
	Hit.ComboStart = 0.3f;
	Hit.Length = 1.0f;
	const float Grace = 0.25f;

	TestFalse(TEXT("A press before the window does not chain (no mashing)"),
		UEvacMeleeComboDefinition::CanAcceptNextHit(Hit, 0.2f, 1.f, Grace));
	TestTrue(TEXT("A press inside the swing chains"), UEvacMeleeComboDefinition::CanAcceptNextHit(Hit, 0.5f, 1.f, Grace));
	TestTrue(TEXT("A press just after the swing, within the grace, chains"),
		UEvacMeleeComboDefinition::CanAcceptNextHit(Hit, 1.2f, 1.f, Grace));
	TestFalse(TEXT("A press after the grace does not"), UEvacMeleeComboDefinition::CanAcceptNextHit(Hit, 1.3f, 1.f, Grace));

	// A tool at double speed has every time halved.
	TestFalse(TEXT("Fast tool: before its window"), UEvacMeleeComboDefinition::CanAcceptNextHit(Hit, 0.1f, 2.f, Grace));
	TestTrue(TEXT("Fast tool: inside its window"), UEvacMeleeComboDefinition::CanAcceptNextHit(Hit, 0.2f, 2.f, Grace));
	TestFalse(TEXT("Fast tool: after its grace"), UEvacMeleeComboDefinition::CanAcceptNextHit(Hit, 0.8f, 2.f, Grace));

	TestFalse(TEXT("A zero play rate is treated as 1"), UEvacMeleeComboDefinition::CanAcceptNextHit(Hit, 0.2f, 0.f, Grace));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacMeleeComboAskTest, "Evac.Combat.Melee.ServerFollowsAsk",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacMeleeComboAskTest::RunTest(const FString& Parameters)
{
	using EAsk = UEvacMeleeComboDefinition::EAskAction;
	const int32 Hits = 3;
	// The server is in the same hit as the press.
	TestTrue(TEXT("Same hit, still swinging: the next hit follows the swing"),
		UEvacMeleeComboDefinition::ResolveAsk(0, 0, true, Hits) == EAsk::AskNext);
	TestTrue(TEXT("Same hit, already recovering: the next hit starts now"),
		UEvacMeleeComboDefinition::ResolveAsk(1, 1, false, Hits) == EAsk::StartNext);
	// The jitter case: the player pressed just after their second hit started, and the server is still in the first.
	TestTrue(TEXT("The server is behind: the ask waits for its hit"),
		UEvacMeleeComboDefinition::ResolveAsk(1, 0, true, Hits) == EAsk::Remember);
	TestTrue(TEXT("The server is past that hit: an old ask is dropped"),
		UEvacMeleeComboDefinition::ResolveAsk(0, 1, true, Hits) == EAsk::Ignore);
	TestTrue(TEXT("No hit after the last one"), UEvacMeleeComboDefinition::ResolveAsk(2, 2, true, Hits) == EAsk::Ignore);
	TestTrue(TEXT("A broken index is dropped"), UEvacMeleeComboDefinition::ResolveAsk(-1, 0, true, Hits) == EAsk::Ignore);
	return true;
}

#endif
