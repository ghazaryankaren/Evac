#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "Characters/EvacEnemyCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionComponent.h"
#include "Vehicle/EvacFuelTankComponent.h"
#include "Vehicle/EvacVehicle.h"
#include "Vehicle/EvacVehicleDefinition.h"

namespace EvacVehicleNetworkTests
{
	/** Above this speed the vehicle is really driving, not just rolling. */
	constexpr float DrivingKmh = 15.f;

	/** Below this speed the vehicle counts as stopped. */
	constexpr float StoppedKmh = 1.f;

	/**
	 * How far the vehicle has to travel on both machines before the guest brakes, cm: well beyond any replication correction. The
	 * gym's pickup has 26 m of empty floor in front of it and comes to a stop after 9 m.
	 */
	constexpr double LeastWay = 500.0;

	/**
	 * Largest distance between the guest's copy and the server's vehicle at rest, cm. They rest 3 cm apart. At 25 km/h under this
	 * lag they are 47 cm apart, so copies that kept that distance would not pass.
	 */
	constexpr double RestGap = 15.0;

	/** The engine takes 1.2 s to start, and then the vehicle needs time to travel. */
	constexpr double DriveSeconds = 20.0;
}

/**
 * The guest drives and the host rides along. Both sit in the vehicle on both machines, the guest's machine drives it, the
 * server's vehicle goes the same way, and both copies come to rest at the same place. Then both get out on foot.
 */
TEST_CLASS_WITH_BASE_AND_FLAGS(VehicleRide, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	TWeakObjectPtr<AEvacVehicle> ServerVehicle;
	TWeakObjectPtr<AEvacVehicle> GuestVehicle;
	FVector ServerStart = FVector::ZeroVector;
	FVector GuestStart = FVector::ZeroVector;

	/** Where the server put the guest outside the vehicle. */
	FVector ExitSpot = FVector::ZeroVector;

	TEST_METHOD(GuestDrivesHostRides)
	{
		BoardBoth();
		Network
			.ThenGuest(TEXT("The guest steps on the throttle"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(GuestVehicle.IsValid()));
				GuestVehicle->SetThrottle(1.f);
			})
			.UntilServer(TEXT("The server's vehicle drives"), [this](FState& State)
			{
				return IsDrivenAway();
			}, EvacVehicleNetworkTests::DriveSeconds)
			.ThenGuest(TEXT("The guest brakes"), [this](FState& State)
			{
				Brake();
			})
			.UntilGuest(TEXT("The guest's copy stops"), [this](FState& State)
			{
				return HoldOnHandbrakeOnceStopped();
			}, EvacVehicleNetworkTests::DriveSeconds)
			// The server's vehicle stops on the guest's braking, and the guest's last brake input takes time to arrive.
			.UntilServer(TEXT("Both copies rest at the same place and stay there"), [this](FState& State)
			{
				return HasSettled(State, AreCopiesTogether());
			}, EvacVehicleNetworkTests::DriveSeconds)
			.ThenServer(TEXT("Both get out"), [this](FState& State)
			{
				LetBothOut();
			})
			.UntilGuest(TEXT("The guest is on foot and sees the host on foot"), [this](FState& State)
			{
				return AreBothOnFoot(State);
			});
	}

	/**
	 * The detach, the empty seat and the new place reach the driver's machine at different times. In any order the survivor has to
	 * end up at the exit spot and collide again.
	 */
	TEST_METHOD(DriverStandsWhereServerPutThem)
	{
		FindParkedVehicle();
		Network
			.ThenServer(TEXT("The guest gets in at the wheel"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(ServerVehicle->BoardAsDriver(ServerGuest.Get()), TEXT("The guest could not take the wheel")));
			})
			.UntilGuest(TEXT("The guest drives and sits in the seat"), [this](FState& State)
			{
				return IsGuestAtWheel(State);
			})
			.ThenServer(TEXT("The guest gets out"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(ServerVehicle->ExitOccupant(ServerGuest.Get()), TEXT("The guest could not get out")));
				ExitSpot = ServerGuest->GetActorLocation();
			});
		CheckGuestStaysOutside();
	}

	/** A passenger does not own the vehicle, so the request goes through their own survivor. */
	TEST_METHOD(PassengerGetsOutOnOwnRequest)
	{
		FindParkedVehicle();
		Network
			.ThenServer(TEXT("The host at the wheel, the guest beside"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(ServerVehicle->BoardAsDriver(ServerHost.Get()), TEXT("The host could not take the wheel")));
				ASSERT_THAT(IsTrue(ServerVehicle->BoardAsPassenger(ServerGuest.Get()), TEXT("The guest could not get in")));
			})
			.UntilGuest(TEXT("The guest sits there on its machine"), [this](FState& State)
			{
				return SitsIn(FindOwnSurvivor(State), FindCopy(State.World, ServerVehicle));
			})
			.ThenGuest(TEXT("The guest presses the button"), [this](FState& State)
			{
				PressInteract(State);
			})
			.UntilServer(TEXT("The server lets the guest out"), [this](FState& State)
			{
				ExitSpot = ServerGuest.IsValid() ? ServerGuest->GetActorLocation() : FVector::ZeroVector;
				return ServerGuest.IsValid() && !ServerGuest->IsInVehicle();
			});
		CheckGuestStaysOutside();
	}

	/**
	 * Enemies approach a vehicle that players are getting into. One at the driver's door must not turn the passenger's door into the
	 * driver's.
	 */
	TEST_METHOD(EnemyAtDriversDoorBlocksNobody)
	{
		FindSurvivors();
		Network
			.UntilServer(TEXT("The vehicle stands on the server"), [this](FState& State)
			{
				ServerVehicle = FindOnly<AEvacVehicle>(State);
				return StandsOnWheels(State, ServerVehicle.Get());
			})
			.ThenServer(TEXT("It stands with both its sides free"), [this](FState& State)
			{
				MoveToOpenFloor(ServerVehicle.Get());
			})
			.ThenServer(TEXT("With an enemy at the driver's door the passenger's leads to the passenger's seat"), [this](FState& State)
			{
				CheckDoorsWithEnemy(State);
			});
	}

	/** The first steps of a test: the vehicle at rest, with room to get out on both sides. */
	void FindParkedVehicle()
	{
		FindSurvivors();
		Network
			.UntilServer(TEXT("The vehicle stands on the server"), [this](FState& State)
			{
				ServerVehicle = FindOnly<AEvacVehicle>(State);
				return StandsOnWheels(State, ServerVehicle.Get());
			})
			.ThenServer(TEXT("It moves to the open floor"), [this](FState& State)
			{
				MoveToOpenFloor(ServerVehicle.Get());
			})
			.UntilServer(TEXT("It stands there"), [this](FState& State)
			{
				return StandsOnWheels(State, ServerVehicle.Get());
			});
	}

	/** Whether this copy of the survivor is in the vehicle and attached to it. Both must be copies from the same machine. */
	static bool SitsIn(const AEvacSurvivorCharacter* Survivor, const AEvacVehicle* Vehicle)
	{
		return IsValid(Survivor)
			&& IsValid(Vehicle)
			&& Survivor->GetCurrentVehicle() == Vehicle
			&& Survivor->GetAttachParentActor() == Vehicle;
	}

	/** On the guest's machine. */
	bool IsGuestAtWheel(const FState& State) const
	{
		const APlayerController* Controller = State.World->GetFirstPlayerController();
		const AEvacVehicle* Vehicle = FindCopy(State.World, ServerVehicle);
		return IsValid(Controller) && Controller->GetPawn() == Vehicle && SitsIn(FindCopy(State.World, ServerGuest), Vehicle);
	}

	/** Runs on the guest's machine and takes the same path as the player's input. */
	void PressInteract(const FState& State)
	{
		AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
		ASSERT_THAT(IsNotNull(Guest, TEXT("The guest has no survivor")));
		Guest->GetInteraction()->StartInteract();
	}

	/** The last steps of a test. The guest's machine comes first, because its moves place the survivor on the server too. */
	void CheckGuestStaysOutside()
	{
		Network
			.UntilGuest(TEXT("The guest stands at the exit spot on its machine and stays there"), [this](FState& State)
			{
				return HasSettled(State, StandsAtExit(FindOwnSurvivor(State)));
			})
			.UntilServer(TEXT("And on the server"), [this](FState& State)
			{
				return HasSettled(State, StandsAtExit(ServerGuest.Get()));
			});
	}

	/** Whether this copy of the survivor is on foot at the exit spot and collides again. */
	bool StandsAtExit(const AEvacSurvivorCharacter* Survivor) const
	{
		if (!IsAt(Survivor, ExitSpot) || Survivor->IsInVehicle() || IsValid(Survivor->GetAttachParentActor()))
		{
			return false;
		}
		const bool bCollides = Survivor->GetCapsuleComponent()->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics;
		return bCollides && Survivor->GetCharacterMovement()->IsMovingOnGround();
	}

	void CheckDoorsWithEnemy(const FState& State)
	{
		const UEvacInteractableComponent* Door = ServerVehicle->GetPassengerDoor();
		ASSERT_THAT(IsTrue(Door->IsAvailableTo(ServerGuest.Get()), TEXT("The door refuses the guest even without an enemy")));
		UClass* EnemyClass = LoadClass<AEvacEnemyCharacter>(nullptr, EnemyClassPath);
		const UEvacVehicleDefinition* Definition = ServerVehicle->GetDefinition();
		ASSERT_THAT(IsTrue(IsValid(EnemyClass) && IsValid(Definition) && Definition->DriverExitOffsets.Num() > 0));
		FVector Spot = ServerVehicle->GetActorTransform().TransformPosition(Definition->DriverExitOffsets[0]);
		Spot.Z = ServerHost->GetActorLocation().Z;
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AEvacEnemyCharacter* Enemy = State.World->SpawnActor<AEvacEnemyCharacter>(EnemyClass, FTransform(Spot), SpawnParams);
		ASSERT_THAT(IsNotNull(Enemy, TEXT("No enemy")));
		const bool bToSeat = Door->IsAvailableTo(ServerGuest.Get());
		const bool bToWheel = ServerVehicle->GetPassengerDriveDoor()->IsAvailableTo(ServerGuest.Get());
		Enemy->Destroy();
		ASSERT_THAT(IsTrue(bToSeat && !bToWheel, TEXT("The passenger's door leads to the wheel")));
	}

	void BoardBoth()
	{
		FindSurvivors();
		Network
			.UntilServer(TEXT("The vehicle on the server"), [this](FState& State)
			{
				ServerVehicle = FindOnly<AEvacVehicle>(State);
				return ServerVehicle.IsValid();
			})
			.ThenServer(TEXT("The guest at the wheel, the host beside"), [this](FState& State)
			{
				SeatBoth();
			})
			.UntilGuest(TEXT("The guest drives, both sit in it"), [this](FState& State)
			{
				return FindSeatedOnGuest(State);
			});
	}

	void SeatBoth()
	{
		// The gym's vehicle starts with an empty tank.
		ServerVehicle->GetFuelTank()->SetFueled(true);
		ASSERT_THAT(IsTrue(ServerVehicle->BoardAsDriver(ServerGuest.Get()), TEXT("The guest could not take the wheel")));
		ASSERT_THAT(IsTrue(ServerVehicle->BoardAsPassenger(ServerHost.Get()), TEXT("The host could not get in")));
		ServerStart = ServerVehicle->GetActorLocation();
	}

	/** Polled. Finds the guest's copy of the vehicle and records where it stands once the guest drives it and both sit in it. */
	bool FindSeatedOnGuest(const FState& State)
	{
		GuestVehicle = FindCopy(State.World, ServerVehicle);
		const AEvacSurvivorCharacter* Guest = FindCopy(State.World, ServerGuest);
		const AEvacSurvivorCharacter* Host = FindCopy(State.World, ServerHost);
		const APlayerController* Controller = State.World->GetFirstPlayerController();
		if (!GuestVehicle.IsValid() || !IsValid(Guest) || !IsValid(Host) || !IsValid(Controller))
		{
			return false;
		}
		const bool bDrives = Controller->GetPawn() == GuestVehicle.Get() && GuestVehicle->GetDriver() == Guest;
		const bool bBothIn = Guest->GetCurrentVehicle() == GuestVehicle.Get() && Host->GetCurrentVehicle() == GuestVehicle.Get();
		GuestStart = GuestVehicle->GetActorLocation();
		return bDrives && bBothIn;
	}

	bool IsDrivenAway() const
	{
		if (!ServerVehicle.IsValid())
		{
			return false;
		}
		const bool bFast = ServerVehicle->GetForwardSpeedKmh() > EvacVehicleNetworkTests::DrivingKmh;
		return bFast && FVector::Dist(ServerStart, ServerVehicle->GetActorLocation()) > EvacVehicleNetworkTests::LeastWay;
	}

	void Brake()
	{
		ASSERT_THAT(IsTrue(GuestVehicle.IsValid()));
		GuestVehicle->SetThrottle(0.f);
		GuestVehicle->SetBrake(1.f);
	}

	/**
	 * Polled. Also releases the brake: almost at rest, a held brake turns into reverse, so the vehicle would roll through zero
	 * and back. The handbrake takes over at that point, as a driver would do. A frame that missed the moment finds the speed
	 * below 0 and does the same.
	 */
	bool HoldOnHandbrakeOnceStopped()
	{
		if (!GuestVehicle.IsValid() || GuestVehicle->GetForwardSpeedKmh() >= EvacVehicleNetworkTests::StoppedKmh)
		{
			return false;
		}
		GuestVehicle->SetBrake(0.f);
		GuestVehicle->SetHandbrake(true);
		return true;
	}

	bool AreCopiesTogether() const
	{
		if (!ServerVehicle.IsValid() || !GuestVehicle.IsValid())
		{
			return false;
		}
		const bool bServerRests = FMath::Abs(ServerVehicle->GetForwardSpeedKmh()) < EvacVehicleNetworkTests::StoppedKmh;
		const bool bGuestRests = FMath::Abs(GuestVehicle->GetForwardSpeedKmh()) < EvacVehicleNetworkTests::StoppedKmh;
		const bool bServerWent = FVector::Dist(ServerStart, ServerVehicle->GetActorLocation()) > EvacVehicleNetworkTests::LeastWay;
		const bool bGuestWent = FVector::Dist(GuestStart, GuestVehicle->GetActorLocation()) > EvacVehicleNetworkTests::LeastWay;
		const double Gap = FVector::Dist(ServerVehicle->GetActorLocation(), GuestVehicle->GetActorLocation());
		return bServerRests && bGuestRests && bServerWent && bGuestWent && Gap < EvacVehicleNetworkTests::RestGap;
	}

	void LetBothOut()
	{
		ASSERT_THAT(IsTrue(ServerVehicle.IsValid() && ServerGuest.IsValid() && ServerHost.IsValid()));
		ASSERT_THAT(IsTrue(ServerVehicle->ExitOccupant(ServerGuest.Get()), TEXT("The driver could not get out")));
		ASSERT_THAT(IsTrue(ServerVehicle->ExitOccupant(ServerHost.Get()), TEXT("The passenger could not get out")));
	}

	bool AreBothOnFoot(const FState& State) const
	{
		const AEvacSurvivorCharacter* Guest = FindCopy(State.World, ServerGuest);
		const AEvacSurvivorCharacter* Host = FindCopy(State.World, ServerHost);
		const APlayerController* Controller = State.World->GetFirstPlayerController();
		if (!IsValid(Guest) || !IsValid(Host) || !IsValid(Controller))
		{
			return false;
		}
		return Controller->GetPawn() == Guest && !Guest->IsInVehicle() && !Host->IsInVehicle();
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
