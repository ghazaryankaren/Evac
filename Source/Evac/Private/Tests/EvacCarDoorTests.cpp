#include "Misc/AutomationTest.h"
#include "Vehicle/EvacCarDoorComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacCarDoorSwingTest, "Evac.Vehicle.DoorSwing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacCarDoorSwingTest::RunTest(const FString& Parameters)
{
	constexpr float Open = 0.35f;
	constexpr float Hold = 0.6f;
	constexpr float Close = 0.45f;
	const auto GetOpenAt = [](float Seconds)
	{
		return FEvacCarDoorSwing::GetOpenAmount(Seconds, Open, Hold, Close);
	};

	TestEqual(TEXT("Shut before the swing"), GetOpenAt(-1.f), 0.f);
	TestEqual(TEXT("Shut at its start"), GetOpenAt(0.f), 0.f);
	TestTrue(TEXT("Past halfway at half the opening time: it slows as it opens"), GetOpenAt(Open * 0.5f) > 0.5f);
	TestEqual(TEXT("Fully open once opened"), GetOpenAt(Open), 1.f);
	TestEqual(TEXT("Open while it holds"), GetOpenAt(Open + Hold * 0.5f), 1.f);
	TestTrue(TEXT("Shutting after the hold"), GetOpenAt(Open + Hold + Close * 0.5f) < 1.f && GetOpenAt(Open + Hold + Close * 0.5f) > 0.f);
	TestEqual(TEXT("Shut after the swing"), GetOpenAt(Open + Hold + Close + 0.1f), 0.f);

	float Last = 0.f;
	for (float Seconds = 0.f; Seconds <= Open; Seconds += 0.01f)
	{
		TestTrue(*FString::Printf(TEXT("Only opens while opening (%.2f s)"), Seconds), GetOpenAt(Seconds) >= Last);
		Last = GetOpenAt(Seconds);
	}
	for (float Seconds = Open + Hold; Seconds <= Open + Hold + Close; Seconds += 0.01f)
	{
		TestTrue(*FString::Printf(TEXT("Only shuts while shutting (%.2f s)"), Seconds), GetOpenAt(Seconds) <= Last);
		Last = GetOpenAt(Seconds);
	}

	// Swinging again from the current position: the opening curve 1 - (1 - a)^2 reaches amount A at a = 1 - sqrt(1 - A).
	for (const float Amount : { 0.f, 0.3f, 0.75f, 1.f })
	{
		const float Resume = (1.f - FMath::Sqrt(1.f - Amount)) * Open;
		TestEqual(*FString::Printf(TEXT("Swinging again from %.2f open does not jump"), Amount), GetOpenAt(Resume), Amount, 1e-4f);
	}
	return true;
}

#endif
