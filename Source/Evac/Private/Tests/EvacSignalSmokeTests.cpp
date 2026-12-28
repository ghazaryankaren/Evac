#include "Misc/AutomationTest.h"
#include "Waves/EvacSignalSmoke.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacSignalSmokePhaseTest, "Evac.Waves.SignalSmoke.Phase",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacSignalSmokePhaseTest::RunTest(const FString& Parameters)
{
	constexpr float Descent = 12.5f;
	const FEvacSignalSmokePhase Far = FEvacSignalSmokePhase::GetPhaseAt(60.f, Descent);
	TestEqual(TEXT("far: all the smoke"), Far.Spawn, 1.f);
	TestEqual(TEXT("far: nobody blows it"), Far.Wash, 0.f);
	TestEqual(TEXT("far: dense"), Far.Opacity, 1.f);
	const FEvacSignalSmokePhase Half = FEvacSignalSmokePhase::GetPhaseAt(0.5f * Descent, Descent);
	TestTrue(TEXT("coming down: less smoke, blown apart, thinner"),
		Half.Spawn < 0.5f && Half.Wash > 0.5f && Half.Opacity < 1.f && Half.Opacity > 0.f);
	const FEvacSignalSmokePhase Down = FEvacSignalSmokePhase::GetPhaseAt(0.f, Descent);
	TestEqual(TEXT("down: no new smoke"), Down.Spawn, 0.f);
	TestEqual(TEXT("down: none left in the air"), Down.Opacity, 0.f);
	float Last = 1.f;
	for (float Left = Descent; Left >= 0.f; Left -= 0.5f)
	{
		const float Opacity = FEvacSignalSmokePhase::GetPhaseAt(Left, Descent).Opacity;
		TestTrue(TEXT("never thicker again"), Opacity <= Last + UE_KINDA_SMALL_NUMBER);
		Last = Opacity;
	}
	TestEqual(TEXT("no descent: there until the touchdown"), FEvacSignalSmokePhase::GetPhaseAt(1.f, 0.f).Opacity, 1.f);
	TestEqual(TEXT("no descent: gone at it"), FEvacSignalSmokePhase::GetPhaseAt(0.f, 0.f).Opacity, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacSignalSmokeThrowTest, "Evac.Waves.SignalSmoke.Throw",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacSignalSmokeThrowTest::RunTest(const FString& Parameters)
{
	const FVector From(100.f, -50.f, 420.f);
	const FVector To(100.f, 450.f, 305.f);
	constexpr float Seconds = 0.95f;
	constexpr float Gravity = -980.f;
	const FVector Velocity = FEvacSignalSmokePhase::GetThrowVelocity(From, To, Seconds, Gravity);
	const FVector At = From + Velocity * Seconds + FVector(0.f, 0.f, 0.5f * Gravity * Seconds * Seconds);
	TestTrue(TEXT("it lands on the spot"), At.Equals(To, 0.1f));
	TestTrue(TEXT("it is thrown up, not down"), Velocity.Z > 0.f);
	return true;
}

#endif
