#include "Vehicle/EvacVehicleExits.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Evac.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "Vehicle/EvacVehicle.h"
#include "Vehicle/EvacVehicleDefinition.h"
#include "Vehicle/EvacVehicleRecoveryComponent.h"
#include "World/EvacCharacterSubsystem.h"

bool FEvacVehicleExits::FindFor(const AEvacVehicle* InVehicle, const AEvacSurvivorCharacter* InCharacter, const bool bInForced,
	const FVector* InGoal, FVector& OutLocation)
{
	if (!IsValid(InVehicle) || !IsValid(InCharacter))
	{
		return false;
	}
	TArray<FVector> OwnSideOffsets;
	TArray<FVector> OtherSideOffsets;
	if (const UEvacVehicleDefinition* Definition = InVehicle->GetDefinition(); IsValid(Definition))
	{
		const bool bDriver = InCharacter == InVehicle->GetDriver();
		OwnSideOffsets = bDriver ? Definition->DriverExitOffsets : Definition->PassengerExitOffsets;
		OtherSideOffsets = bDriver ? Definition->PassengerExitOffsets : Definition->DriverExitOffsets;
	}
	if (InGoal != nullptr && FindLocationWithWayTo(InVehicle, InCharacter, OwnSideOffsets, *InGoal, OutLocation))
	{
		return true;
	}
	if (FindLocation(InVehicle, InCharacter, OwnSideOffsets, OutLocation))
	{
		return true;
	}
	if (!bInForced)
	{
		return false;
	}
	if (!FindLocation(InVehicle, InCharacter, OtherSideOffsets, OutLocation))
	{
		// This far above the vehicle's origin the character stands on the roof, cm.
		constexpr float OverRoof = 250.f;
		OutLocation = InVehicle->GetActorLocation() + FVector(0.f, 0.f, OverRoof);
		UE_LOG(LogEvac, Warning, TEXT("%s: no room on either side for %s, put out on the roof"), *InVehicle->GetName(),
			*InCharacter->GetName());
	}
	return true;
}

bool FEvacVehicleExits::FindReturnSpot(const AEvacVehicle* InVehicle, const AEvacSurvivorCharacter* InCharacter,
	const bool bInDriverSideFirst, const TArray<FTransform>& InTaken, FTransform& OutSpot)
{
	const UEvacVehicleDefinition* Definition = IsValid(InVehicle) ? InVehicle->GetDefinition() : nullptr;
	if (!IsValid(InCharacter) || !IsValid(Definition))
	{
		return false;
	}
	TArray<FVector> Offsets = bInDriverSideFirst ? Definition->DriverExitOffsets : Definition->PassengerExitOffsets;
	Offsets.Append(bInDriverSideFirst ? Definition->PassengerExitOffsets : Definition->DriverExitOffsets);
	const UCapsuleComponent* Capsule = InCharacter->GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	// Between two survivors, cm.
	constexpr float Gap = 10.f;
	const float Apart = 2.f * Radius + Gap;
	// How far to stay clear of the body, cm: a capsule touching the vehicle would push it away when its collision is back on.
	constexpr float Margin = 40.f;
	const FCollisionShape Clearance = FCollisionShape::MakeCapsule(Radius + Margin, Capsule->GetScaledCapsuleHalfHeight());
	for (const FVector& Offset : Offsets)
	{
		// The exit spots are right at the doors, so the margin first moves them away from the body.
		const bool bSide = FMath::Abs(Offset.Y) >= FMath::Abs(Offset.X);
		const FVector AwaySide(0.f, FMath::Sign(Offset.Y) * Margin, 0.f);
		const FVector AwayEnd(FMath::Sign(Offset.X) * Margin, 0.f, 0.f);
		const FVector Away = bSide ? AwaySide : AwayEnd;
		FVector Location;
		if (!FindLocation(InVehicle, InCharacter, { Offset + Away }, Location))
		{
			continue;
		}
		if (InVehicle->GetMesh()->OverlapComponent(Location, FQuat::Identity, Clearance))
		{
			continue;
		}
		const bool bFree = !InTaken.ContainsByPredicate([&Location, Apart](const FTransform& Other)
		{
			return FVector::Dist2D(Other.GetLocation(), Location) < Apart;
		});
		if (bFree)
		{
			OutSpot = FTransform(FRotator(0.f, InVehicle->GetActorRotation().Yaw, 0.f), Location);
			return true;
		}
	}
	return false;
}

bool FEvacVehicleExits::IsDriverDoorBlocked(const AEvacVehicle* Vehicle, const AEvacSurvivorCharacter* Character)
{
	const UEvacVehicleDefinition* Definition = IsValid(Vehicle) ? Vehicle->GetDefinition() : nullptr;
	if (!IsValid(Definition) || Definition->DriverExitOffsets.IsEmpty())
	{
		return false;
	}
	// The driver's first exit spot is the one at the door, where a character also stands to get in.
	FVector Spot;
	TArray<AActor*> People;
	if (const UEvacCharacterSubsystem* Characters = UEvacCharacterSubsystem::Get(Vehicle))
	{
		People.Append(Characters->GetAll());
	}
	return !FindLocation(Vehicle, Character, { Definition->DriverExitOffsets[0] }, Spot, People);
}

bool FEvacVehicleExits::FindLocation(const AEvacVehicle* InVehicle, const AEvacSurvivorCharacter* InCharacter,
	const TArray<FVector>& InOffsets, FVector& OutLocation, const TArray<AActor*>& InIgnored /*= {}*/)
{
	const UEvacVehicleDefinition* Definition = IsValid(InVehicle) ? InVehicle->GetDefinition() : nullptr;
	if (!IsValid(InCharacter) || !IsValid(Definition))
	{
		return false;
	}

	const UCapsuleComponent* Capsule = InCharacter->GetCapsuleComponent();
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
	const ECollisionChannel Channel = Capsule->GetCollisionObjectType();
	// Use the responses of a standing character: the capsule of a downed one lets pawns and vehicles through, and a spot found
	// with it could be inside the vehicle.
	const UCapsuleComponent* Standing = GetDefault<AEvacSurvivorCharacter>(InCharacter->GetClass())->GetCapsuleComponent();
	FCollisionQueryParams Query(SCENE_QUERY_STAT(EvacVehicleExit), /*bInTraceComplex=*/false, InCharacter);
	Query.AddIgnoredActors(InIgnored);
	// The other occupant sits in the cab and must not block a spot.
	for (const AEvacSurvivorCharacter* Occupant : { InVehicle->GetDriver(), InVehicle->GetPassenger() })
	{
		if (IsValid(Occupant) && Occupant != InCharacter)
		{
			Query.AddIgnoredActor(Occupant);
		}
	}
	const FCollisionResponseParams Response(
		IsValid(Standing) ? Standing->GetCollisionResponseToChannels() : Capsule->GetCollisionResponseToChannels());

	// Yaw only, because a tilted vehicle would aim the offsets into the ground or the sky. If it lies on its side, its origin is
	// far from the middle of its body, so the spots are placed around the middle instead. Only the server knows that it lies there,
	// which is enough: the doors are disabled then, so clients need no spots.
	const FVector Forward = InVehicle->GetActorForwardVector().GetSafeNormal2D();
	const FRotator Yaw(0.f, Forward.IsNearlyZero() ? InVehicle->GetActorRotation().Yaw : Forward.Rotation().Yaw, 0.f);
	const FVector Middle = InVehicle->GetMesh()->Bounds.Origin;
	const FVector Place = InVehicle->GetActorLocation();
	const FVector Origin = InVehicle->GetRecovery()->IsTipped() ? FVector(Middle.X, Middle.Y, Place.Z) : Place;
	for (const FVector& Offset : InOffsets)
	{
		const FVector Start = Origin + Yaw.RotateVector(Offset);
		const FVector End = Start - FVector(0.f, 0.f, Definition->ExitGroundTraceDistance);

		// Swept down, the capsule stops where it would stand, which also proves that it fits along the way.
		FHitResult Ground;
		if (!InVehicle->GetWorld()->SweepSingleByChannel(Ground, Start, End, FQuat::Identity, Channel, Shape, Query, Response))
		{
			continue;
		}
		// The vehicle is deliberately not ignored: landing on it means that the spot is above or below it.
		if (Ground.bStartPenetrating || Ground.GetActor() == InVehicle || !InCharacter->GetCharacterMovement()->IsWalkable(Ground))
		{
			continue;
		}
		OutLocation = Ground.Location;
		return true;
	}
	return false;
}

bool FEvacVehicleExits::FindLocationWithWayTo(const AEvacVehicle* InVehicle, const AEvacSurvivorCharacter* InCharacter,
	const TArray<FVector>& InOffsets, const FVector& InGoal, FVector& OutLocation)
{
	// Half sizes of the search for the nearest walkable ground around the goal and around a spot, cm.
	const FVector GoalReach(200.f, 200.f, 300.f);
	const FVector SpotReach(150.f, 150.f, 250.f);
	if (!IsValid(InVehicle) || !IsValid(InCharacter))
	{
		return false;
	}
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(InVehicle->GetWorld());
	if (!IsValid(Navigation))
	{
		return false;
	}
	const ANavigationData* NavData = Navigation->GetNavDataForProps(InCharacter->GetNavAgentPropertiesRef(), InGoal);
	FNavLocation GoalOnNavigation;
	if (!IsValid(NavData) || !Navigation->ProjectPointToNavigation(InGoal, GoalOnNavigation, GoalReach, NavData))
	{
		return false;
	}
	for (const FVector& Offset : InOffsets)
	{
		FVector Spot;
		if (!FindLocation(InVehicle, InCharacter, { Offset }, Spot))
		{
			continue;
		}
		// The spots are right against the body, on ground that the vehicle cuts out of navigation. The nearest walkable ground
		// decides which side of the vehicle a spot is on.
		FNavLocation SpotOnNavigation;
		if (!Navigation->ProjectPointToNavigation(Spot, SpotOnNavigation, SpotReach, NavData))
		{
			continue;
		}
		const FPathFindingQuery Query(InVehicle, *NavData, SpotOnNavigation.Location, GoalOnNavigation.Location);
		const FPathFindingResult Way = Navigation->FindPathSync(Query);
		if (Way.IsSuccessful() && !Way.IsPartial())
		{
			OutLocation = Spot;
			return true;
		}
	}
	return false;
}
