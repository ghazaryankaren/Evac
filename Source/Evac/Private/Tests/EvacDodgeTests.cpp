#include "Combat/EvacGameplayAbility_Dodge.h"
#include "EvacGameplayTags.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacDodgeDirectionTest, "Evac.Combat.Dodge.Direction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacDodgeDirectionTest::RunTest(const FString& Parameters)
{
	// The camera looks along +Y (yaw 90): W pushes the stick to +Y, A to +X, D to -X, S to -Y. The body faces yaw 70.
	constexpr float View = 90.f;
	constexpr float Body = 70.f;
	// Checks the yaw of the roll for that stick direction.
	const auto Rolls = [this](const TCHAR* What, float X, float Y, float Wanted) -> void
	{
		float Yaw = 0.f;
		const bool bRolls = UEvacGameplayAbility_Dodge::TryPickYaw(FVector(X, Y, 0.f).GetClampedToMaxSize(1.f), View, Body, Yaw);
		TestTrue(What, bRolls && FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, Wanted)) < 0.1f);
	};
	const auto Stays = [this](const TCHAR* What, float X, float Y)
	{
		float Yaw = 0.f;
		TestFalse(What, UEvacGameplayAbility_Dodge::TryPickYaw(FVector(X, Y, 0.f).GetClampedToMaxSize(1.f), View, Body, Yaw));
	};
	Rolls(TEXT("W: ahead"), 0.f, 1.f, 90.f);
	Rolls(TEXT("A: to the left"), 1.f, 0.f, 0.f);
	Rolls(TEXT("D: to the right"), -1.f, 0.f, 180.f);
	Rolls(TEXT("W+A: between them"), 1.f, 1.f, 45.f);
	Rolls(TEXT("Half a stick to the left: to the left"), 0.5f, 0.f, 0.f);
	Rolls(TEXT("The stick at rest: where the body faces"), 0.f, 0.f, Body);
	Rolls(TEXT("A stick barely touched: the same"), 0.f, -0.05f, Body);
	Stays(TEXT("S: no roll back"), 0.f, -1.f);
	Stays(TEXT("S+A: none"), 1.f, -1.f);
	Stays(TEXT("S+D: none"), -1.f, -1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacDodgeEventTest, "Evac.Combat.Dodge.Event",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacDodgeEventTest::RunTest(const FString& Parameters)
{
	// What the player's machine sends is what the server reads.
	const FGameplayEventData Event = UEvacGameplayAbility_Dodge::MakeEvent(GetDefault<AActor>(), -135.f);
	TestEqual(TEXT("The way of the roll"), Event.EventMagnitude, -135.f);
	TestTrue(TEXT("The dodge's event"), Event.EventTag == UE::Evac::GameplayTags::Event_Dodge);
	return true;
}

#endif
