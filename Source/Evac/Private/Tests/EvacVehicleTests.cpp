#include "Match/EvacSurvivalRules.h"
#include "Misc/AutomationTest.h"
#include "Vehicle/EvacFuelTankComponent.h"
#include "Vehicle/EvacGasCanDefinition.h"
#include "Vehicle/EvacRamBarrier.h"
#include "Vehicle/EvacVehicle.h"
#include "Vehicle/EvacVehicleDefinition.h"
#include "Vehicle/EvacVehicleLockComponent.h"
#include "Vehicle/EvacVehicleMovementComponent.h"
#include "Vehicle/EvacVehicleRecoveryComponent.h"
#include "Vehicle/EvacVehicleSeatsComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacVehicleTippedTest, "Evac.Vehicle.Tipped",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacVehicleTippedTest::RunTest(const FString& Parameters)
{
	// The pickup's values: more than 60 degrees from upright and below 5 km/h.
	TestFalse(TEXT("On its wheels"), UEvacVehicleRecoveryComponent::IsTippedPose(0.f, 0.f, 60.f, 5.f));
	TestFalse(TEXT("Leaning on a slope or a ramp"), UEvacVehicleRecoveryComponent::IsTippedPose(35.f, 0.f, 60.f, 5.f));
	TestTrue(TEXT("On its side, still"), UEvacVehicleRecoveryComponent::IsTippedPose(90.f, 0.f, 60.f, 5.f));
	TestTrue(TEXT("On its roof, still"), UEvacVehicleRecoveryComponent::IsTippedPose(180.f, 1.f, 60.f, 5.f));
	TestFalse(TEXT("Still rolling over: not yet"), UEvacVehicleRecoveryComponent::IsTippedPose(90.f, 30.f, 60.f, 5.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacVehicleCabinHitTest, "Evac.Vehicle.CabinHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacVehicleCabinHitTest::RunTest(const FString& Parameters)
{
	using USeats = UEvacVehicleSeatsComponent;
	// Seats as on the pickup: the driver on the left (-Y), the passenger on the right (+Y).
	const FVector Driver(52.f, -53.f, 175.f);
	const FVector Passenger(63.f, 53.f, 169.f);
	TestEqual(TEXT("A hit on the left door reaches the driver"),
		USeats::FindNearestTakenSeat(FVector(50.f, -130.f, 150.f), Driver, Passenger, { .bDriver = true, .bPassenger = true }), 0);
	TestEqual(TEXT("A hit on the right door reaches the passenger"),
		USeats::FindNearestTakenSeat(FVector(50.f, 130.f, 150.f), Driver, Passenger, { .bDriver = true, .bPassenger = true }), 1);
	TestEqual(TEXT("Alone at the wheel: any hit reaches the driver"),
		USeats::FindNearestTakenSeat(FVector(50.f, 130.f, 150.f), Driver, Passenger, { .bDriver = true }), 0);
	TestEqual(TEXT("Alone as passenger: any hit reaches the passenger"),
		USeats::FindNearestTakenSeat(FVector(50.f, -130.f, 150.f), Driver, Passenger, { .bPassenger = true }), 1);
	TestEqual(TEXT("Empty: nobody"),
		USeats::FindNearestTakenSeat(FVector::ZeroVector, Driver, Passenger, {}), static_cast<int32>(INDEX_NONE));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacVehicleFuelTest, "Evac.Vehicle.Fuel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacVehicleFuelTest::RunTest(const FString& Parameters)
{
	// A trip uses 20% of the tank, so a full one lasts for five.
	constexpr float Trip = 40000.f;
	const float FullTank = 5.f * Trip / 100.f;
	float Fuel = 1.f;
	Fuel = UEvacFuelTankComponent::GetFuelAfter(Fuel, Trip, FullTank);
	TestNearlyEqual(TEXT("One trip: 80 % left"), Fuel, 0.8f, 0.0001f);
	for (int32 Step = 0; Step < 1000; ++Step)
	{
		Fuel = UEvacFuelTankComponent::GetFuelAfter(Fuel, 3.f * Trip / 1000.f, FullTank);
	}
	TestNearlyEqual(TEXT("Three more, frame by frame: 20 % left"), Fuel, 0.2f, 0.001f);
	TestEqual(TEXT("And farther than the rest reaches: dry, not below"),
		UEvacFuelTankComponent::GetFuelAfter(Fuel, 2.f * Trip, FullTank), 0.f);
	TestEqual(TEXT("Standing still spends nothing"), UEvacFuelTankComponent::GetFuelAfter(0.5f, 0.f, FullTank), 0.5f);
	TestEqual(TEXT("No distance set: no spending"), UEvacFuelTankComponent::GetFuelAfter(0.5f, Trip, 0.f), 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacPourByArmsTest, "Evac.Vehicle.PourByArms",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacPourByArmsTest::RunTest(const FString& Parameters)
{
	UEvacGasCanDefinition* Can = NewObject<UEvacGasCanDefinition>();
	Can->PourLiftStartTime = 1.f;
	Can->PourLiftTime = 1.f;
	Can->PourLowerTime = 1.f;
	// An 8 s hold: the can is up by 2 s and goes down from 7 s on.
	TestEqual(TEXT("The can on its way up: nothing yet"), Can->GetPouredShare(2.f, 8.f), 0.f);
	TestNearlyEqual(TEXT("Half way between"), Can->GetPouredShare(4.5f, 8.f), 0.5f, 0.001f);
	TestEqual(TEXT("It starts down: all of it"), Can->GetPouredShare(7.f, 8.f), 1.f);
	TestEqual(TEXT("And stays so"), Can->GetPouredShare(9.f, 8.f), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacVehicleSpeedLimitTest, "Evac.Vehicle.SpeedLimit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacVehicleSpeedLimitTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Well under the limit: all the throttle"), UEvacVehicleMovementComponent::GetThrottleShareAtSpeed(30.f, 60.f), 1.f);
	TestEqual(TEXT("Halfway into the last 5 km/h: half"), UEvacVehicleMovementComponent::GetThrottleShareAtSpeed(57.5f, 60.f), 0.5f);
	TestEqual(TEXT("At the limit: none"), UEvacVehicleMovementComponent::GetThrottleShareAtSpeed(60.f, 60.f), 0.f);
	TestEqual(TEXT("Over it (downhill): none"), UEvacVehicleMovementComponent::GetThrottleShareAtSpeed(70.f, 60.f), 0.f);
	TestEqual(TEXT("No limit set: all"), UEvacVehicleMovementComponent::GetThrottleShareAtSpeed(200.f, 0.f), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacRamBarrierTest, "Evac.Vehicle.RamBarrier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacRamBarrierTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("Rolling up to it: it holds"), AEvacRamBarrier::ShouldBreakAt(8.f, 8.f, 15.f));
	TestTrue(TEXT("Straight at it at the speed: it breaks"), AEvacRamBarrier::ShouldBreakAt(15.f, 15.f, 15.f));
	TestTrue(TEXT("From the other side too"), AEvacRamBarrier::ShouldBreakAt(30.f, -30.f, 15.f));
	TestTrue(TEXT("At 50 degrees, 20 km/h: it breaks"), AEvacRamBarrier::ShouldBreakAt(20.f, 12.9f, 15.f));
	TestFalse(TEXT("Driving along it, not into it"), AEvacRamBarrier::ShouldBreakAt(40.f, 2.f, 15.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacVehicleWristOnRimTest, "Evac.Vehicle.WristOnRim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacVehicleWristOnRimTest::RunTest(const FString& Parameters)
{
	// A steering wheel standing upright in front of the driver, who faces +X: the normal toward them is -X.
	UEvacVehicleDefinition* Data = NewObject<UEvacVehicleDefinition>();
	FVector Wrist;
	TestFalse(TEXT("No rim, no grip"), Data->TryGetWristOnRim(0.f, Wrist));
	Data->SteeringRimCenter = FVector(100.f, -50.f, 150.f);
	Data->SteeringRimNormal = FVector(-1.f, 0.f, 0.f);
	Data->SteeringRimRadius = 20.f;
	Data->WristOut = 5.f;
	Data->WristBack = 4.f;
	TestTrue(TEXT("A rim gives a grip"), Data->TryGetWristOnRim(0.f, Wrist));
	TestTrue(TEXT("At 0 the wrist is over the top, out and toward the driver"), Wrist.Equals(FVector(96.f, -50.f, 175.f), 0.01f));
	Data->TryGetWristOnRim(90.f, Wrist);
	TestTrue(TEXT("At 90 it is on the driver's right (+Y)"), Wrist.Equals(FVector(96.f, -25.f, 150.f), 0.01f));
	Data->TryGetWristOnRim(-90.f, Wrist);
	TestTrue(TEXT("At -90 on the left"), Wrist.Equals(FVector(96.f, -75.f, 150.f), 0.01f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacVehicleReturnDriverTest, "Evac.Vehicle.ReturnDriver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacVehicleReturnDriverTest::RunTest(const FString& Parameters)
{
	// Both players come back in the car with the last driver at the wheel. The bot never drives.
	TestEqual(TEXT("Two players: the second drove last, the second drives"), FEvacSurvivalRules::ChooseReturnDriver({ true, true }, 1), 1);
	TestEqual(TEXT("With the bot: the player drives"), FEvacSurvivalRules::ChooseReturnDriver({ false, true }, 1), 1);
	TestEqual(TEXT("The last driver left and the bot plays it: the other player drives"),
		FEvacSurvivalRules::ChooseReturnDriver({ true, false }, 1), 0);
	TestEqual(TEXT("The last driver is gone altogether: a player drives"),
		FEvacSurvivalRules::ChooseReturnDriver({ false, true }, INDEX_NONE), 1);
	TestEqual(TEXT("No player: nobody"), FEvacSurvivalRules::ChooseReturnDriver({ false }, 0), static_cast<int32>(INDEX_NONE));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacVehicleKeysTest, "Evac.Vehicle.Keys",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacVehicleKeysTest::RunTest(const FString& Parameters)
{
	// The player who took the keys gets in first. The other one cannot get in before them.
	TestFalse(TEXT("Locked: not for one without the keys"), UEvacVehicleLockComponent::CanOpenFor({ .bLocked = true }));
	TestTrue(TEXT("Locked: for the holder"), UEvacVehicleLockComponent::CanOpenFor({ .bLocked = true, .bHoldsKeys = true }));
	TestTrue(TEXT("Open: for everybody"), UEvacVehicleLockComponent::CanOpenFor({}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacVehicleTrailDirectionTest, "Evac.Vehicle.TrailDirection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacVehicleTrailDirectionTest::RunTest(const FString& Parameters)
{
	using URecovery = UEvacVehicleRecoveryComponent;
	// East, then a turn to the north.
	const TArray<FVector> Trail = { FVector(0.f, 0.f, 0.f), FVector(1000.f, 0.f, 0.f), FVector(1000.f, 1000.f, 0.f) };
	const FVector Nose(0.f, -1.f, 0.f);
	TestTrue(TEXT("Toward the next point"), URecovery::GetTrailDirection(Trail, 0, Nose).Equals(FVector(1.f, 0.f, 0.f), 0.001f));
	TestTrue(TEXT("At the turn: the way it went on"),
		URecovery::GetTrailDirection(Trail, 1, Nose).Equals(FVector(0.f, 1.f, 0.f), 0.001f));
	TestTrue(TEXT("At the end: the way it came"), URecovery::GetTrailDirection(Trail, 2, Nose).Equals(FVector(0.f, 1.f, 0.f), 0.001f));
	TestTrue(TEXT("A single point: as the nose points"),
		URecovery::GetTrailDirection({ FVector(5.f, 5.f, 0.f) }, 0, Nose).Equals(Nose, 0.001f));
	TestTrue(TEXT("Straight down: as the nose points"),
		URecovery::GetTrailDirection({ FVector::ZeroVector, FVector(0.f, 0.f, -400.f) }, 0, Nose).Equals(Nose, 0.001f));
	TestTrue(TEXT("Uphill: along the slope"),
		URecovery::GetTrailDirection({ FVector::ZeroVector, FVector(300.f, 0.f, 400.f) }, 0, Nose).Equals(FVector(0.6f, 0.f, 0.8f),
			0.001f));
	return true;
}

#endif
