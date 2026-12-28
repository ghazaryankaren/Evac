#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "Characters/EvacSurvivorCharacter.h"
#include "Components/CapsuleComponent.h"
#include "UObject/StrongObjectPtr.h"
#include "Vehicle/EvacFuelTankComponent.h"
#include "Vehicle/EvacRamBarrier.h"
#include "Vehicle/EvacVehicle.h"
#include "World/EvacPushable.h"

namespace EvacRamNetworkTests
{
	const TCHAR* const DumpsterPath = TEXT("/Game/Evac/Environment/BP_Dumpster.BP_Dumpster_C");

	/** From the vehicle to what it runs into, cm. By then it does 58 km/h, its top speed: at 30 km/h the news is in time. */
	constexpr double ObstacleDistance = 3500.0;

	/** The guest has driven through once the middle of the vehicle is this far past the obstacle, cm. */
	constexpr double DrivenPast = 300.0;

	/**
	 * The most speed that the guest's vehicle may lose on the way, km/h. A stop against the obstacle takes all of it, and on open
	 * floor the speed on the guest's machine already jumps by up to 15.
	 */
	constexpr float MostSpeedLost = 30.f;

	/** The engine takes 1.2 s to start, and then the vehicle needs time to travel. */
	constexpr double DriveSeconds = 20.0;
}

/**
 * The guest drives at full speed into something that a vehicle knocks aside. The server knocks it aside in time, but the news of
 * that reaches the guest's machine no sooner than their vehicle reaches the obstacle there.
 */
TEST_CLASS_WITH_BASE_AND_FLAGS(Ram, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	/** Strong, to survive the garbage collection when a map loads. */
	TStrongObjectPtr<UClass> DumpsterClass;

	TWeakObjectPtr<AEvacVehicle> ServerVehicle;
	TWeakObjectPtr<AEvacVehicle> GuestVehicle;
	TWeakObjectPtr<AActor> ServerObstacle;
	TWeakObjectPtr<AActor> GuestObstacle;
	FVector DriveStart = FVector::ZeroVector;
	FVector DriveDirection = FVector::ForwardVector;

	/** Of the guest's vehicle on the guest's machine, km/h. */
	float FastestKmh = 0.f;
	float SpeedLostKmh = 0.f;

	BEFORE_EACH()
	{
		TEvacNetworkTest::Setup();
		DumpsterClass.Reset(LoadClass<AEvacPushable>(nullptr, EvacRamNetworkTests::DumpsterPath));
		ASSERT_THAT(IsNotNull(DumpsterClass.Get()));
	}

	TEST_METHOD(GuestDrivesThroughDumpster)
	{
		PutGuestBefore([this](UWorld* World, const FTransform& Place) -> AActor*
		{
			return World->SpawnActor<AEvacPushable>(DumpsterClass.Get(), Place);
		});
		DriveThrough();
	}

	TEST_METHOD(GuestDrivesThroughFence)
	{
		TestRunner->AddExpectedMessagePlain(TEXT("no panel mesh"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);
		PutGuestBefore([](UWorld* World, const FTransform& Place) -> AActor*
		{
			return World->SpawnActor<AEvacRamBarrier>(AEvacRamBarrier::StaticClass(), Place);
		});
		DriveThrough();
	}

	/** The first steps of a test. Spawn runs on the server and gets the place in front of the vehicle, on the floor. */
	void PutGuestBefore(TFunction<AActor*(UWorld*, const FTransform&)> Spawn)
	{
		FindSurvivors();
		Network
			.UntilServer(TEXT("The vehicle stands on the server"), [this](FState& State)
			{
				ServerVehicle = FindOnly<AEvacVehicle>(State);
				return StandsOnWheels(State, ServerVehicle.Get());
			})
			.ThenServer(TEXT("Open floor"), [this](FState& State)
			{
				MoveToOpenFloor(ServerVehicle.Get());
			})
			.UntilServer(TEXT("It stands there"), [this](FState& State)
			{
				return StandsOnWheels(State, ServerVehicle.Get());
			})
			.ThenServer(TEXT("The guest at the wheel, the obstacle in front"), [this, Spawn](FState& State)
			{
				SeatGuestBefore(State.World, Spawn);
			})
			.UntilGuest(TEXT("The guest drives and sees the obstacle"), [this](FState& State)
			{
				return FindOnGuest(State);
			});
	}

	void SeatGuestBefore(UWorld* World, const TFunction<AActor*(UWorld*, const FTransform&)>& Spawn)
	{
		// The gym's vehicle starts with an empty tank.
		ServerVehicle->GetFuelTank()->SetFueled(true);
		ASSERT_THAT(IsTrue(ServerVehicle->BoardAsDriver(ServerGuest.Get()), TEXT("The guest could not take the wheel")));
		const double Floor = ServerHost->GetActorLocation().Z - ServerHost->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		DriveDirection = ServerVehicle->GetActorForwardVector().GetSafeNormal2D();
		FVector Spot = ServerVehicle->GetActorLocation() + DriveDirection * EvacRamNetworkTests::ObstacleDistance;
		Spot.Z = Floor;
		ServerObstacle = Spawn(World, FTransform(DriveDirection.Rotation(), Spot));
		ASSERT_THAT(IsTrue(ServerObstacle.IsValid(), TEXT("No obstacle")));
	}

	/** Also notes where the drive starts. */
	bool FindOnGuest(const FState& State)
	{
		GuestVehicle = FindCopy(State.World, ServerVehicle);
		GuestObstacle = FindCopy(State.World, ServerObstacle);
		const APlayerController* Controller = State.World->GetFirstPlayerController();
		if (!GuestVehicle.IsValid() || !GuestObstacle.IsValid() || !IsValid(Controller))
		{
			return false;
		}
		DriveStart = GuestVehicle->GetActorLocation();
		return Controller->GetPawn() == GuestVehicle.Get() && GuestObstacle->HasActorBegunPlay();
	}

	/** The last steps of a test. */
	void DriveThrough()
	{
		Network
			.ThenGuest(TEXT("The guest steps on the throttle"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(GuestVehicle.IsValid()));
				GuestVehicle->SetThrottle(1.f);
			})
			.UntilGuest(TEXT("The guest's vehicle is past the obstacle"), [this](FState& State)
			{
				return HasDrivenPast();
			}, EvacRamNetworkTests::DriveSeconds)
			.ThenGuest(TEXT("Nothing stopped it"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(SpeedLostKmh < EvacRamNetworkTests::MostSpeedLost,
					FString::Printf(TEXT("The guest's vehicle lost %.1f of its %.1f km/h"), SpeedLostKmh, FastestKmh)));
			});
	}

	/** Polled every frame. Also keeps the guest's top speed and how much of it was lost. */
	bool HasDrivenPast()
	{
		if (!GuestVehicle.IsValid())
		{
			return false;
		}
		const float SpeedKmh = GuestVehicle->GetForwardSpeedKmh();
		FastestKmh = FMath::Max(FastestKmh, SpeedKmh);
		SpeedLostKmh = FMath::Max(SpeedLostKmh, FastestKmh - SpeedKmh);
		const double Way = (GuestVehicle->GetActorLocation() - DriveStart) | DriveDirection;
		return Way > EvacRamNetworkTests::ObstacleDistance + EvacRamNetworkTests::DrivenPast;
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
