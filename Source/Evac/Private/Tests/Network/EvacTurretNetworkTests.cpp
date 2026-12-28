#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "UObject/StrongObjectPtr.h"
#include "Vehicle/EvacTurretComponent.h"
#include "Vehicle/EvacVehicle.h"
#include "World/EvacBreakableBlock.h"

namespace EvacTurretNetworkTests
{
	const TCHAR* const BlockPath = TEXT("/Game/Evac/Environment/BP_BreakableBlock.BP_BreakableBlock_C");

	/** From the vehicle to the block at its right side, cm: well within the gun's 80 m. */
	constexpr double BlockDistance = 1500.0;

	/** More bullets than the block needs to break, and fewer than the server takes at once after a pause. */
	constexpr int32 Bullets = 10;

	/** The server takes as many at once again after this long, game time, s. */
	constexpr double PauseSeconds = 1.5;
}

/** The server compares what the turret's gunner reports with where the gun points. */
TEST_CLASS_WITH_BASE_AND_FLAGS(Turret, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	/** Strong, to survive the garbage collection when a map loads. */
	TStrongObjectPtr<UClass> BlockClass;

	TWeakObjectPtr<AEvacVehicle> Vehicle;
	TWeakObjectPtr<AEvacBreakableBlock> Block;
	double PauseEnd = 0.0;

	BEFORE_EACH()
	{
		TEvacNetworkTest::Setup();
		BlockClass.Reset(LoadClass<AEvacBreakableBlock>(nullptr, EvacTurretNetworkTests::BlockPath));
		ASSERT_THAT(IsNotNull(BlockClass.Get()));
	}

	/** The second burst shows that the first one was refused for its aim alone. */
	TEST_METHOD(HitOnThingOffAimIsRefused)
	{
		FindSurvivors();
		Network
			.UntilServer(TEXT("The vehicle stands on the server"), [this](FState& State)
			{
				Vehicle = FindOnly<AEvacVehicle>(State);
				return StandsOnWheels(State, Vehicle.Get());
			})
			.ThenServer(TEXT("The host mans its gun, a block stands to the right"), [this](FState& State)
			{
				ManGunBesideBlock(State.World);
			})
			.ThenServer(TEXT("The gun points ahead, the report names the block"), [this](FState& State)
			{
				ReportHitsOnBlock(Vehicle->GetTurret()->GetForwardVector());
				PauseEnd = State.World->GetTimeSeconds() + EvacTurretNetworkTests::PauseSeconds;
			})
			.ThenServer(TEXT("The block stands"), [this](FState& State)
			{
				ASSERT_THAT(IsFalse(Block->IsBroken(), TEXT("The block broke from bullets that flew elsewhere")));
			})
			.UntilServer(TEXT("The server takes a burst again"), [this](FState& State)
			{
				return State.World->GetTimeSeconds() > PauseEnd;
			})
			.ThenServer(TEXT("The gun points at the block"), [this](FState& State)
			{
				ReportHitsOnBlock(Block->GetComponentsBoundingBox().GetCenter() - Vehicle->GetTurret()->GetComponentLocation());
				ASSERT_THAT(IsTrue(Block->IsBroken(), TEXT("The block stands after a burst aimed at it")));
			});
	}

	void ManGunBesideBlock(UWorld* World)
	{
		ASSERT_THAT(IsTrue(Vehicle->BoardAsDriver(ServerHost.Get()), TEXT("The host could not take the wheel")));
		ASSERT_THAT(IsNotNull(Vehicle->GetTurret()->GetGunnerController(), TEXT("Nobody mans the gun")));
		FVector Place = Vehicle->GetActorLocation() + Vehicle->GetActorRightVector() * EvacTurretNetworkTests::BlockDistance;
		Place.Z = ServerGuest->GetActorLocation().Z - ServerGuest->GetSimpleCollisionHalfHeight();
		Block = World->SpawnActor<AEvacBreakableBlock>(BlockClass.Get(), FTransform(Place));
		ASSERT_THAT(IsTrue(Block.IsValid(), TEXT("No block")));
	}

	/** Reports a burst that hit the block, fired along Direction, world space. */
	void ReportHitsOnBlock(const FVector& Direction)
	{
		UEvacTurretComponent* Turret = Vehicle->GetTurret();
		const FRotator Aim = Turret->GetComponentTransform().InverseTransformVectorNoScale(Direction).Rotation();
		FEvacTurretShot Shot;
		Shot.Yaw = FRotator::CompressAxisToShort(Aim.Yaw);
		Shot.Pitch = FRotator::CompressAxisToShort(Aim.Pitch);
		Shot.Place = Block->GetComponentsBoundingBox().GetCenter();
		for (int32 Bullet = 0; Bullet < EvacTurretNetworkTests::Bullets; ++Bullet)
		{
			Turret->AcceptShot(Turret->GetGunnerController(), Shot);
		}
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
