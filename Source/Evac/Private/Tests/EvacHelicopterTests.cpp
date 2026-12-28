#include "Misc/AutomationTest.h"
#include "Waves/EvacHelicopter.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacHelicopterFlightTest, "Evac.Waves.HelicopterFlight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacHelicopterFlightTest::RunTest(const FString& Parameters)
{
	constexpr float Approach = 20.f;
	constexpr float Distance = 6000.f;
	constexpr float Height = 2500.f;

	const FVector2D Start = FEvacHelicopterFlight::GetOffset(Approach, Approach, Distance, Height);
	TestEqual(TEXT("At the start of the approach: behind the pad"), Start.X, static_cast<double>(-Distance));
	TestEqual(TEXT("At the start of the approach: high"), Start.Y, static_cast<double>(Height));

	const FVector2D Before = FEvacHelicopterFlight::GetOffset(Approach + 30.f, Approach, Distance, Height);
	TestTrue(TEXT("Earlier than the approach it stays at the start"), Before.Equals(Start));

	const FVector2D Landed = FEvacHelicopterFlight::GetOffset(0.f, Approach, Distance, Height);
	TestTrue(TEXT("When the hold ends it is on the pad"), Landed.IsNearlyZero());
	TestTrue(TEXT("Past the end it stays on the pad"), FEvacHelicopterFlight::GetOffset(-5.f, Approach, Distance, Height).IsNearlyZero());

	const FVector2D Halfway = FEvacHelicopterFlight::GetOffset(Approach * 0.5f, Approach, Distance, Height);
	TestEqual(TEXT("Halfway it still has all its height"), Halfway.Y, static_cast<double>(Height));
	TestTrue(TEXT("Halfway it has come more than half the way: it slows toward the end"), Halfway.X > -Distance * 0.5f);

	double LastForward = -Distance - 1.0;
	double LastUp = Height + 1.0;
	for (float SecondsLeft = Approach; SecondsLeft >= 0.f; SecondsLeft -= 0.5f)
	{
		const FVector2D Offset = FEvacHelicopterFlight::GetOffset(SecondsLeft, Approach, Distance, Height);
		TestTrue(*FString::Printf(TEXT("Only comes closer (%.1f s left)"), SecondsLeft), Offset.X >= LastForward);
		TestTrue(*FString::Printf(TEXT("Never climbs (%.1f s left)"), SecondsLeft), Offset.Y <= LastUp);
		LastForward = Offset.X;
		LastUp = Offset.Y;
	}

	TestTrue(TEXT("Without an approach time it is already on the pad"),
		FEvacHelicopterFlight::GetOffset(10.f, 0.f, Distance, Height).IsNearlyZero());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacHelicopterDepartureTest, "Evac.Waves.HelicopterDeparture",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacHelicopterDepartureTest::RunTest(const FString& Parameters)
{
	constexpr float Climb = 4.f;
	constexpr float Height = 2500.f;
	constexpr float Acceleration = 600.f;
	constexpr float Lean = 3.6f;

	TestTrue(TEXT("Before the lift-off it sits on the pad"),
		FEvacHelicopterFlight::GetDepartureOffset(-1.f, Climb, Height, Acceleration, Lean).IsNearlyZero());
	TestTrue(TEXT("At the lift-off it sits on the pad"),
		FEvacHelicopterFlight::GetDepartureOffset(0.f, Climb, Height, Acceleration, Lean).IsNearlyZero());

	const FVector2D Turning = FEvacHelicopterFlight::GetDepartureOffset(Lean, Climb, Height, Acceleration, Lean);
	TestEqual(TEXT("While it turns it only climbs, no way forward"), Turning.X, 0.0);
	TestTrue(TEXT("While it turns it is off the pad"), Turning.Y > Height * 0.5f);

	const FVector2D Climbed = FEvacHelicopterFlight::GetDepartureOffset(Climb, Climb, Height, Acceleration, Lean);
	TestEqual(TEXT("At the end of the climb it is at the climb's height"), Climbed.Y, static_cast<double>(Height), 1.0);

	double LastForward = -1.0;
	double LastUp = -1.0;
	for (float Seconds = 0.f; Seconds <= 10.f; Seconds += 0.25f)
	{
		const FVector2D Offset = FEvacHelicopterFlight::GetDepartureOffset(Seconds, Climb, Height, Acceleration, Lean);
		TestTrue(*FString::Printf(TEXT("Only goes on (%.2f s)"), Seconds), Offset.X >= LastForward);
		TestTrue(*FString::Printf(TEXT("Never sinks (%.2f s)"), Seconds), Offset.Y >= LastUp);
		LastForward = Offset.X;
		LastUp = Offset.Y;
	}
	// Half the acceleration times the square of the time since leaning: 0.5 * 600 * 4^2 four seconds after it.
	TestEqual(TEXT("It gathers speed forward"),
		FEvacHelicopterFlight::GetDepartureOffset(Lean + 4.f, Climb, Height, Acceleration, Lean).X, 4800.0, 1.0);
	return true;
}

#endif
