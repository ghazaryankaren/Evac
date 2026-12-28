#include "Match/EvacReturnSpots.h"

#include "Characters/EvacEnemyCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerStart.h"
#include "Vehicle/EvacVehicle.h"
#include "Vehicle/EvacVehicleExits.h"
#include "Vehicle/EvacVehicleRecoveryComponent.h"
#include "World/EvacCharacterSubsystem.h"
#include "World/EvacCheckpoint.h"

namespace EvacReturnSpots
{
	/** A place is safe when no living enemy is closer than this, cm. */
	constexpr float SafeRadius = 2500.f;

	/** The two survivors stand this far to either side of a point on the vehicle's trail, cm. */
	constexpr float TrailSideStep = 120.f;

	/** When no place is safe, the vehicle still goes back at least this far from the nearest enemy, cm. */
	constexpr float LeastRadius = 900.f;

	/** Returns the distance from a point to the nearest living enemy, cm. UE_BIG_NUMBER without enemies or without a world. */
	float GetDistanceToNearestEnemy(const UWorld* World, const FVector& Point)
	{
		float Nearest = UE_BIG_NUMBER;
		const UEvacCharacterSubsystem* Characters = UEvacCharacterSubsystem::Get(World);
		if (!IsValid(Characters))
		{
			return Nearest;
		}
		for (const AEvacEnemyCharacter* Enemy : Characters->GetEnemies())
		{
			if (!Enemy->IsDead())
			{
				Nearest = FMath::Min(Nearest, static_cast<float>(FVector::Dist(Enemy->GetActorLocation(), Point)));
			}
		}
		return Nearest;
	}

	bool IsSafe(const UWorld* World, const FVector& Point)
	{
		return GetDistanceToNearestEnemy(World, Point) >= SafeRadius;
	}

	/** Returns the newest safe point on the trail where the vehicle fits, INDEX_NONE for none. */
	int32 FindNewestSafeOnTrail(const UWorld* World, const AEvacVehicle* Vehicle)
	{
		if (!IsValid(Vehicle))
		{
			return INDEX_NONE;
		}
		const TArray<FVector>& Trail = Vehicle->GetRecovery()->GetTrail();
		for (int32 Point = Trail.Num() - 1; Point >= 0; --Point)
		{
			if (IsSafe(World, Trail[Point]) && Vehicle->GetRecovery()->CanFitOnTrail(Point))
			{
				return Point;
			}
		}
		return INDEX_NONE;
	}

	/** Returns the point on the trail farthest from every enemy where the vehicle fits, INDEX_NONE if all are too close. */
	int32 FindFarthestOnTrail(const UWorld* World, const AEvacVehicle* Vehicle)
	{
		if (!IsValid(Vehicle))
		{
			return INDEX_NONE;
		}
		const TArray<FVector>& Trail = Vehicle->GetRecovery()->GetTrail();
		TArray<TPair<float, int32>> Places;
		for (int32 Point = 0; Point < Trail.Num(); ++Point)
		{
			const float Distance = GetDistanceToNearestEnemy(World, Trail[Point]);
			if (Distance >= LeastRadius)
			{
				Places.Emplace(Distance, Point);
			}
		}
		Places.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B)
		{
			return A.Key > B.Key;
		});
		for (const TPair<float, int32>& Place : Places)
		{
			if (Vehicle->GetRecovery()->CanFitOnTrail(Place.Value))
			{
				return Place.Value;
			}
		}
		return INDEX_NONE;
	}

	/**
	 * Finds where a standing survivor fits on the ground under a point, with nothing in the way. Returns false if there is no
	 * room.
	 */
	bool FindStandingSpot(const UWorld* InWorld, const AEvacSurvivorCharacter* InSurvivor, const FVector& InPoint, const float InYaw,
		FTransform& OutSpot)
	{
		// The ground trace runs from this far above the point to this far below it, cm.
		constexpr float SearchUp = 250.f;
		constexpr float SearchDown = 300.f;
		if (!IsValid(InWorld) || !IsValid(InSurvivor))
		{
			return false;
		}
		// The size from the class defaults, because a downed or crouched survivor has a different one now.
		const UCapsuleComponent* Capsule = GetDefault<AEvacSurvivorCharacter>(InSurvivor->GetClass())->GetCapsuleComponent();
		const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),
			Capsule->GetScaledCapsuleHalfHeight());
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(EvacReturnSpot), /*bInTraceComplex=*/false, InSurvivor);
		const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());
		const FVector From = InPoint + FVector(0.f, 0.f, SearchUp);
		const FVector To = InPoint - FVector(0.f, 0.f, SearchDown);
		FHitResult Ground;
		const bool bGround = InWorld->SweepSingleByChannel(Ground, From, To, FQuat::Identity, Capsule->GetCollisionObjectType(), Shape,
			Query, Response);
		if (!bGround || Ground.bStartPenetrating || !InSurvivor->GetCharacterMovement()->IsWalkable(Ground))
		{
			return false;
		}
		if (IsValid(Ground.GetActor()) && Ground.GetActor()->IsA<AEvacVehicle>())
		{
			return false;
		}
		OutSpot = FTransform(FRotator(0.f, InYaw, 0.f), Ground.Location);
		return true;
	}

	/**
	 * Returns the horizontal direction in which the vehicle was going at a point on its trail. For a trail of one point, the
	 * direction it faces.
	 */
	FVector GetWayOnTrail(const AEvacVehicle* Vehicle, const int32 Point)
	{
		if (!IsValid(Vehicle))
		{
			return FVector::ForwardVector;
		}
		const TArray<FVector>& Trail = Vehicle->GetRecovery()->GetTrail();
		FVector Way = Vehicle->GetActorForwardVector();
		if (Point + 1 < Trail.Num())
		{
			Way = Trail[Point + 1] - Trail[Point];
		}
		else if (Point > 0)
		{
			Way = Trail[Point] - Trail[Point - 1];
		}
		return Way.GetSafeNormal2D();
	}
}

TArray<FTransform> FEvacReturnSpots::FindReturnSpots(const UWorld* World, const AEvacCheckpoint* Checkpoint,
	const TArray<AEvacSurvivorCharacter*>& Survivors)
{
	TArray<FTransform> Spots;
	if (IsValid(Checkpoint))
	{
		Spots = Checkpoint->GetSpawnTransforms();
	}
	else
	{
		for (TActorIterator<APlayerStart> It(World); It; ++It)
		{
			Spots.Add(It->GetActorTransform());
		}
	}
	// Without room next to its vehicle, the checkpoint's arrows are used.
	if (const AEvacVehicle* Vehicle = IsValid(Checkpoint) ? Checkpoint->GetReturnVehicle() : nullptr)
	{
		const TArray<FTransform> ByVehicle = FindVehicleReturnSpots(Vehicle, Survivors);
		if (ByVehicle.Num() == Survivors.Num() && ByVehicle.Num() > 0)
		{
			Spots = ByVehicle;
		}
	}
	return Spots;
}

TArray<FTransform> FEvacReturnSpots::FindVehicleReturnSpots(const AEvacVehicle* Vehicle,
	const TArray<AEvacSurvivorCharacter*>& Survivors)
{
	TArray<FTransform> Spots;
	if (!IsValid(Vehicle))
	{
		return Spots;
	}
	const UWorld* World = Vehicle->GetWorld();
	if (EvacReturnSpots::IsSafe(World, Vehicle->GetActorLocation()))
	{
		// One at each door, the first survivor on the driver's side.
		for (int32 Index = 0; Index < Survivors.Num(); ++Index)
		{
			const bool bDriverSide = Index % 2 == 0;
			FTransform Spot;
			if (!FEvacVehicleExits::FindReturnSpot(Vehicle, Survivors[Index], bDriverSide, Spots, Spot))
			{
				Spots.Reset();
				break;
			}
			Spots.Add(Spot);
		}
		if (Spots.Num() == Survivors.Num())
		{
			return Spots;
		}
	}
	const TArray<FVector>& Trail = Vehicle->GetRecovery()->GetTrail();
	for (int32 Point = Trail.Num() - 1; Point >= 0; --Point)
	{
		if (!EvacReturnSpots::IsSafe(World, Trail[Point]))
		{
			continue;
		}
		// Side by side across the direction in which the vehicle was going.
		const FVector Along = EvacReturnSpots::GetWayOnTrail(Vehicle, Point);
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Along);
		Spots.Reset();
		for (int32 Index = 0; Index < Survivors.Num(); ++Index)
		{
			const float Step = Index % 2 == 0 ? EvacReturnSpots::TrailSideStep : -EvacReturnSpots::TrailSideStep;
			FTransform Spot;
			if (!EvacReturnSpots::FindStandingSpot(World, Survivors[Index], Trail[Point] + Side * Step, Along.Rotation().Yaw, Spot))
			{
				break;
			}
			Spots.Add(Spot);
		}
		if (Spots.Num() == Survivors.Num())
		{
			return Spots;
		}
	}
	return {};
}

bool FEvacReturnSpots::PutOutOfReach(AEvacVehicle* Vehicle)
{
	if (!IsValid(Vehicle))
	{
		return false;
	}
	const UWorld* World = Vehicle->GetWorld();
	if (EvacReturnSpots::IsSafe(World, Vehicle->GetActorLocation()))
	{
		Vehicle->GetRecovery()->StandStill();
		return true;
	}
	int32 Point = EvacReturnSpots::FindNewestSafeOnTrail(World, Vehicle);
	if (Point == INDEX_NONE)
	{
		// Enemies chasing the vehicle may be near every point on the trail. The best of those points is still better than a
		// return on foot, far behind the vehicle.
		Point = EvacReturnSpots::FindFarthestOnTrail(World, Vehicle);
	}
	if (Point == INDEX_NONE)
	{
		return false;
	}
	Vehicle->GetRecovery()->ReturnAlongTrail(Point);
	return true;
}
