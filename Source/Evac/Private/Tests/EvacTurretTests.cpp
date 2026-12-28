#include "Combat/EvacShotRules.h"
#include "Misc/AutomationTest.h"
#include "Vehicle/EvacTurretRules.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacTurretGunnerTest, "Evac.Vehicle.Turret.Gunner",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacTurretGunnerTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Two players: the passenger"),
		FEvacTurretRules::ChooseGunner({ .bDrives = true, .bRides = true }) == EEvacTurretGunner::Passenger);
	TestTrue(TEXT("With the bot or alone: the driver"), FEvacTurretRules::ChooseGunner({ .bDrives = true }) == EEvacTurretGunner::Driver);
	TestTrue(TEXT("A passenger with nobody at the wheel"),
		FEvacTurretRules::ChooseGunner({ .bRides = true }) == EEvacTurretGunner::Passenger);
	TestTrue(TEXT("No player inside: nobody"), FEvacTurretRules::ChooseGunner({}) == EEvacTurretGunner::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacTurretAimTest, "Evac.Vehicle.Turret.Aim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacTurretAimTest::RunTest(const FString& Parameters)
{
	// FRotator(pitch, yaw, roll).
	TestTrue(TEXT("Too low: the lowest aim"),
		FEvacTurretRules::ClampAim(FRotator(-40.f, 30.f, 0.f), 180.f, -15.f, 45.f).Equals(FRotator(-15.f, 30.f, 0.f), 0.01f));
	TestTrue(TEXT("All the way round: backward is allowed"),
		FEvacTurretRules::ClampAim(FRotator(0.f, 175.f, 0.f), 180.f, -15.f, 45.f).Equals(FRotator(0.f, 175.f, 0.f), 0.01f));
	TestTrue(TEXT("A limited mount stops at its edge"),
		FEvacTurretRules::ClampAim(FRotator(0.f, -170.f, 0.f), 120.f, -15.f, 45.f).Equals(FRotator(0.f, -120.f, 0.f), 0.01f));

	TestEqual(TEXT("All the way round: the short way over the back"), FEvacTurretRules::GetYawBetween(170.f, -170.f, 180.f), 20.f, 0.01f);
	TestEqual(TEXT("Limited: the long way over the nose"), FEvacTurretRules::GetYawBetween(110.f, -110.f, 120.f), -220.f, 0.01f);

	TestTrue(TEXT("Turns no faster than the mount"),
		FEvacTurretRules::TurnToward(FRotator::ZeroRotator, FRotator(20.f, 90.f, 0.f), 8.f, 180.f).Equals(FRotator(8.f, 8.f, 0.f), 0.01f));
	TestTrue(TEXT("Stops on the target"),
		FEvacTurretRules::TurnToward(FRotator(0.f, 85.f, 0.f), FRotator(3.f, 90.f, 0.f), 8.f, 180.f)
			.Equals(FRotator(3.f, 90.f, 0.f), 0.01f));
	const FRotator OverBack = FEvacTurretRules::TurnToward(FRotator(0.f, 176.f, 0.f), FRotator(0.f, -176.f, 0.f), 4.f, 180.f);
	TestTrue(TEXT("Over the back without a jump"), FMath::IsNearlyEqual(FMath::Abs(OverBack.Yaw), 180.0, 0.01));
	TestTrue(TEXT("Other machines: half the way"),
		FEvacTurretRules::EaseToward(FRotator(0.f, 10.f, 0.f), FRotator(10.f, 30.f, 0.f), 0.5f, 180.f)
			.Equals(FRotator(5.f, 20.f, 0.f), 0.01f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacTurretHeatTest, "Evac.Vehicle.Turret.Heat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacTurretHeatTest::RunTest(const FString& Parameters)
{
	// Overheats in 5 s, cools down in 4 s, fires again at 0.35.
	FEvacTurretHeat Heat;
	const FEvacTurretRules::FHeatRates Rates = { .OverheatSeconds = 5.f, .CoolSeconds = 4.f, .CooledShare = 0.35f };
	// Runs the gun's heat for that long, frame by frame.
	const auto Run = [&Heat, Rates](bool bFiring, float Seconds) -> void
	{
		for (float Done = 0.f; Done < Seconds - 0.001f; Done += 0.05f)
		{
			FEvacTurretRules::AdvanceHeat(Heat, bFiring, 0.05f, Rates);
		}
	};
	Run(true, 2.5f);
	TestEqual(TEXT("Half the time: half hot"), Heat.Heat, 0.5f, 0.02f);
	TestFalse(TEXT("And still firing"), Heat.bOverheated);
	Run(false, 1.f);
	TestEqual(TEXT("A second off the trigger cools a quarter"), Heat.Heat, 0.25f, 0.02f);
	Run(true, 4.f);
	TestTrue(TEXT("Held on: overheated"), Heat.bOverheated);
	TestTrue(TEXT("The server takes a shot fired just before it"), FEvacTurretRules::CanAcceptHeat(Heat, 0.35f));
	Run(true, 1.f);
	TestTrue(TEXT("Overheated it cools with the trigger held too"), Heat.bOverheated && Heat.Heat < 0.95f);
	TestFalse(TEXT("The server takes no shot from it"), FEvacTurretRules::CanAcceptHeat(Heat, 0.35f));
	Run(false, 2.5f);
	TestFalse(TEXT("Cooled down enough: it fires again"), Heat.bOverheated);
	TestTrue(TEXT("And the server takes its shots"), FEvacTurretRules::CanAcceptHeat(Heat, 0.35f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacTurretServerCheckTest, "Evac.Vehicle.Turret.ServerCheck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacTurretServerCheckTest::RunTest(const FString& Parameters)
{
	// Fire rate: 0.07 s per shot, up to 5 at once after a pause.
	float Budget = 5.f;
	int32 Taken = 0;
	for (int32 Shot = 0; Shot < 10; ++Shot)
	{
		Taken += FEvacShotRules::TakeShot(Budget, 0.f, 0.07f, 5.f) ? 1 : 0;
	}
	TestEqual(TEXT("Ten at once: only the five saved up"), Taken, 5);
	Taken = 0;
	for (int32 Shot = 0; Shot < 100; ++Shot)
	{
		Taken += FEvacShotRules::TakeShot(Budget, 0.07f, 0.07f, 5.f) ? 1 : 0;
	}
	TestEqual(TEXT("At the gun's own rate: every one"), Taken, 100);
	Budget = 0.f;
	Taken = 0;
	for (int32 Shot = 0; Shot < 100; ++Shot)
	{
		Taken += FEvacShotRules::TakeShot(Budget, 0.035f, 0.07f, 5.f) ? 1 : 0;
	}
	TestTrue(TEXT("Twice as fast: about half of them"), Taken >= 50 && Taken <= 60);
	TestEqual(TEXT("At most a second of shots brought together, and one more"), FEvacShotRules::GetMaxShotBudget(0.1f), 11.f);

	// Hit check: 80 m of range, 9 degrees off the aim, 3 m of vehicle movement.
	const FVector Pivot = FVector::ZeroVector;
	const FVector Aim(1.f, 0.f, 0.f);
	const auto IsPlausible = [&Pivot, &Aim](const FVector& Place)
	{
		return FEvacTurretRules::IsHitPlausible(Pivot, Aim, Place, 8000.f, 9.f, 300.f);
	};
	TestTrue(TEXT("Straight ahead"), IsPlausible(FVector(5000.f, 0.f, 0.f)));
	TestTrue(TEXT("Far off, inside the angle"), IsPlausible(FVector(5000.f, 700.f, 0.f)));
	TestFalse(TEXT("Far off, outside it"), IsPlausible(FVector(5000.f, 1200.f, 0.f)));
	TestTrue(TEXT("Near, 2.5 m aside: the vehicle moved during the trip"), IsPlausible(FVector(800.f, 250.f, 0.f)));
	TestFalse(TEXT("Near, 5 m aside"), IsPlausible(FVector(800.f, 500.f, 0.f)));
	TestFalse(TEXT("Beyond its reach"), IsPlausible(FVector(9000.f, 0.f, 0.f)));
	TestFalse(TEXT("Behind it"), IsPlausible(FVector(-1000.f, 0.f, 0.f)));
	return true;
}

#endif
