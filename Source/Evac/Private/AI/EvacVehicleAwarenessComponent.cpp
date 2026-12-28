#include "AI/EvacVehicleAwarenessComponent.h"

#include "AI/EvacEnemyController.h"
#include "AI/EvacEnemyDefinition.h"
#include "AI/EvacVehicleRules.h"
#include "Characters/EvacEnemyCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/World.h"
#include "Evac.h"
#include "EvacWorldHelpers.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TimerManager.h"
#include "Vehicle/EvacVehicle.h"
#include "World/EvacMissionSubsystem.h"

namespace EvacVehicleAwareness
{
	/** A placed enemy with this actor tag does not go after vehicles, see UEvacEnemyDefinition::VehicleNoticeRange. */
	const FName KeepsPostTag(TEXT("EvacKeepsPost"));

	static bool IsAnyEngineOn(const UEvacMissionSubsystem* Mission)
	{
		return IsValid(Mission) && Mission->GetVehicles().ContainsByPredicate([](const AEvacVehicle* Vehicle)
		{
			return Vehicle->GetEngineState() != EEvacEngineState::Off;
		});
	}
}

UEvacVehicleAwarenessComponent::UEvacVehicleAwarenessComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UEvacVehicleAwarenessComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopLooking();
	Super::EndPlay(EndPlayReason);
}

AEvacEnemyController* UEvacVehicleAwarenessComponent::GetController() const
{
	return CastChecked<AEvacEnemyController>(GetOwner());
}

bool UEvacVehicleAwarenessComponent::IsChasing(const AActor* Vehicle) const
{
	return ChasedVehicle.IsValid() && ChasedVehicle == Vehicle;
}

void UEvacVehicleAwarenessComponent::StartLooking()
{
	StopLooking();
	ForgetVehicle();
	if (UEvacMissionSubsystem* Mission = UEvacMissionSubsystem::Get(this))
	{
		Mission->OnEngineStarted.AddUObject(this, &UEvacVehicleAwarenessComponent::OnEngineStarted);
		if (EvacVehicleAwareness::IsAnyEngineOn(Mission))
		{
			OnEngineStarted();
		}
	}
}

void UEvacVehicleAwarenessComponent::StopLooking()
{
	if (UEvacMissionSubsystem* Mission = UEvacMissionSubsystem::Get(this))
	{
		Mission->OnEngineStarted.RemoveAll(this);
	}
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LookTimerHandle);
	}
}

void UEvacVehicleAwarenessComponent::OnEngineStarted()
{
	// Delay before the first look, s. Random, so that enemies do not all look on the same frame.
	constexpr float ShortestFirstDelay = 0.01f;
	constexpr float LongestFirstDelay = 0.4f;
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	if (!Timers.IsTimerActive(LookTimerHandle))
	{
		Timers.SetTimer(LookTimerHandle, this, &UEvacVehicleAwarenessComponent::LookAround,
			FMath::FRandRange(ShortestFirstDelay, LongestFirstDelay), /*InbLoop=*/false);
	}
}

void UEvacVehicleAwarenessComponent::LookAround()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacVehicleAwarenessComponent::LookAround);
	// Time between looks, s. Random, so that enemies do not all look on the same frame.
	constexpr float ShortestInterval = 0.35f;
	constexpr float LongestInterval = 0.45f;
	// Longer delay after a vehicle with no path to it, s: searching for a long path is expensive.
	constexpr float NoWayDelay = 2.f;
	const AEvacEnemyCharacter* Enemy = Cast<AEvacEnemyCharacter>(GetController()->GetPawn());
	const UEvacEnemyDefinition* Type = GetController()->GetEnemyDefinition();
	bool bHasWay = true;
	if (IsValid(Enemy) && IsValid(Type) && Type->VehicleNoticeRange > 0.f)
	{
		if (ChasedVehicle.IsValid())
		{
			ContinueChase(Enemy, Type);
		}
		else if (!Enemy->ActorHasTag(EvacVehicleAwareness::KeepsPostTag))
		{
			bHasWay = LookForVehicle(Enemy, Type);
		}
	}
	if (ChasedVehicle.IsValid() || EvacVehicleAwareness::IsAnyEngineOn(UEvacMissionSubsystem::Get(this)))
	{
		GetWorld()->GetTimerManager().SetTimer(LookTimerHandle, this, &UEvacVehicleAwarenessComponent::LookAround,
			bHasWay ? FMath::FRandRange(ShortestInterval, LongestInterval) : NoWayDelay, /*InbLoop=*/false);
	}
}

void UEvacVehicleAwarenessComponent::ContinueChase(const AEvacEnemyCharacter* Enemy, const UEvacEnemyDefinition* Type)
{
	const AEvacVehicle* Vehicle = ChasedVehicle.Get();
	if (!IsValid(Enemy) || !IsValid(Type) || !IsValid(Vehicle))
	{
		return;
	}
	const float Distance = FVector::Dist(Vehicle->GetActorLocation(), Enemy->GetActorLocation());
	AEvacSurvivorCharacter* Driver = Vehicle->GetDriver();
	const bool bDriverAlive = IsValid(Driver) && !Driver->IsDead();
	AEvacSurvivorCharacter* Rider = bDriverAlive ? Driver : Vehicle->GetPassenger();
	if (IsValid(Rider) && FEvacVehicleRules::ShouldKeepChasing(Distance, Type->VehicleNoticeRange))
	{
		GetController()->FollowVehicle(Vehicle, Rider);
		return;
	}
	ForgetVehicle();
	GetController()->LoseVehicle();
}

bool UEvacVehicleAwarenessComponent::LookForVehicle(const AEvacEnemyCharacter* Enemy, const UEvacEnemyDefinition* Type)
{
	constexpr float CentimetersInMeter = 100.f;
	const UEvacMissionSubsystem* Mission = UEvacMissionSubsystem::Get(this);
	if (!IsValid(Enemy) || !IsValid(Type) || !IsValid(Mission))
	{
		return true;
	}
	bool bAllHaveWay = true;
	const FVector Here = Enemy->GetActorLocation();
	for (AEvacVehicle* Vehicle : Mission->GetVehicles())
	{
		AEvacSurvivorCharacter* Driver = Vehicle->GetDriver();
		if (!IsValid(Driver)
			|| Driver->IsDead()
			|| Driver->GetTeam() == Enemy->GetTeam()
			|| Vehicle->GetEngineState() == EEvacEngineState::Off)
		{
			continue;
		}
		const FVector ToEnemy = Here - Vehicle->GetActorLocation();
		const FVector Velocity = Vehicle->GetVelocity();
		const float Distance = ToEnemy.Size();
		const float Closing = FVector::DotProduct(Velocity, ToEnemy.GetSafeNormal());
		if (!FEvacVehicleRules::ShouldNotice(Distance, Type->VehicleNoticeRange, Velocity.Size(), Closing))
		{
			continue;
		}
		const bool bKnowsAlready = GetController()->HasTargetIn(Vehicle);
		if (!bKnowsAlready && !IsInOpenWith(Enemy, Vehicle))
		{
			continue;
		}
		if (!HasWayToAttack(Enemy, Type, Vehicle))
		{
			bAllHaveWay = false;
			continue;
		}
		ChasedVehicle = Vehicle;
		UE_LOG(LogEvac, Display, TEXT("EVAC_CAR_NOTICED %s (%s) notices %s from %.0f m, driven by %s at %.0f km/h"), *Enemy->GetName(),
			*Type->GetName(), *Vehicle->GetName(), Distance / CentimetersInMeter, *Driver->GetName(),
			Velocity.Size() * UE::Evac::CmPerSecondToKmh);
		if (!bKnowsAlready)
		{
			GetController()->NoticeDriver(Driver, Vehicle->GetActorLocation());
		}
		return true;
	}
	return bAllHaveWay;
}

bool UEvacVehicleAwarenessComponent::IsInOpenWith(const AEvacEnemyCharacter* Enemy, const AEvacVehicle* Vehicle) const
{
	// Height of the vehicle's roof above its origin, cm.
	constexpr float RoofHeight = 220.f;
	// How far above the eyes and the roof the second trace goes, cm: about the height of a street lamp.
	constexpr float Over = 500.f;
	if (!IsValid(Enemy) || !IsValid(Vehicle))
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacCarNotice), /*bInTraceComplex=*/false, Enemy);
	Params.AddIgnoredActor(Vehicle);
	// People, vehicles and loose objects do not hide the vehicle.
	FCollisionResponseParams Responses(ECR_Block);
	Responses.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
	Responses.CollisionResponse.SetResponse(ECC_Vehicle, ECR_Ignore);
	Responses.CollisionResponse.SetResponse(ECC_PhysicsBody, ECR_Ignore);
	const auto IsClear = [this, &Params, &Responses](const FVector& From, const FVector& To)
	{
		return !GetWorld()->LineTraceTestByChannel(From, To, ECC_Visibility, Params, Responses);
	};
	const FVector Eyes = Enemy->GetPawnViewLocation();
	const FVector Roof = Vehicle->GetActorLocation() + FVector(0.f, 0.f, RoofHeight);
	if (IsClear(Eyes, Roof))
	{
		return true;
	}
	// An engine can be heard over a container, a truck or a fence, but not over a house or through the roof of a building.
	const FVector OverEyes = Eyes + FVector(0.f, 0.f, Over);
	const FVector OverRoof(Roof.X, Roof.Y, FMath::Max(Roof.Z, Eyes.Z) + Over);
	return IsClear(Eyes, OverEyes) && IsClear(OverEyes, OverRoof) && IsClear(OverRoof, Roof);
}

bool UEvacVehicleAwarenessComponent::HasWayToAttack(const AEvacEnemyCharacter* Enemy, const UEvacEnemyDefinition* Type,
	const AEvacVehicle* Vehicle) const
{
	// Search extent for projecting the vehicle's location onto the navmesh, cm.
	const FVector VehiclePlaceExtent(300.f, 300.f, 300.f);
	// The path may end this far from the vehicle even with a short attack range, cm: the vehicle cuts the ground around it out of
	// the navmesh.
	constexpr float LeastReach = 450.f;
	// Longest path as a multiple of the straight distance, plus a margin in cm: around a corner, but not around the block.
	constexpr double LongestPathShare = 1.6;
	constexpr double LongestPathMargin = 1500.0;
	if (!IsValid(Enemy) || !IsValid(Type) || !IsValid(Vehicle))
	{
		return false;
	}
	const FVector Here = Enemy->GetActorLocation();
	const FVector Place = Vehicle->GetActorLocation();
	const AEvacEnemyController* Controller = GetController();
	const FNavAgentProperties& Walker = Controller->GetNavAgentPropertiesRef();
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* NavData = IsValid(Navigation) ? Navigation->GetNavDataForProps(Walker, Here) : nullptr;
	FNavLocation From;
	FNavLocation To;
	if (!IsValid(NavData)
		|| !Navigation->ProjectPointToNavigation(Here, From, AEvacAIController::OwnPlaceExtent, NavData)
		|| !Navigation->ProjectPointToNavigation(Place, To, VehiclePlaceExtent, NavData))
	{
		return false;
	}
	const FPathFindingResult Way = Navigation->FindPathSync(FPathFindingQuery(Controller, *NavData, From.Location, To.Location));
	if (!Way.IsSuccessful() || !Way.Path.IsValid() || Way.Path->GetPathPoints().IsEmpty())
	{
		return false;
	}
	// A path cut short by a roadblock is still good enough for a shooter that can fire from its end.
	const float Reach = FMath::Max(Type->AttackRange, LeastReach);
	return FVector::Dist2D(Way.Path->GetPathPoints().Last().Location, Place) <= Reach
		&& Way.Path->GetLength() <= LongestPathShare * FVector::Dist2D(From.Location, Place) + LongestPathMargin;
}
