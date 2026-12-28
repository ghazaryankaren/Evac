#include "AI/EvacAIAgent.h"

#include "AbilitySystemComponent.h"
#include "AI/EvacAIController.h"
#include "AI/EvacAIDefinition.h"
#include "AI/EvacBotController.h"
#include "AI/EvacEnemyController.h"
#include "AI/EvacEnemyDefinition.h"
#include "AI/EvacVehicleRules.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/World.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"

FEvacAIAgent::FEvacAIAgent(AAIController* InController)
{
	Controller = Cast<AEvacAIController>(InController);
	ensureMsgf(::IsValid(Controller) || !::IsValid(InController), TEXT("AI: %s is not an Evac AI controller, its tree does nothing"),
		*GetNameSafe(InController));
	Character = ::IsValid(Controller) ? Cast<AEvacCharacter>(Controller->GetPawn()) : nullptr;
	Definition = ::IsValid(Controller) ? Controller->GetAIDefinition() : nullptr;
	const AEvacEnemyController* EnemyController = Cast<AEvacEnemyController>(InController);
	EnemyDefinition = ::IsValid(EnemyController) ? EnemyController->GetEnemyDefinition() : nullptr;
}

bool FEvacAIAgent::IsValid() const
{
	return ::IsValid(Controller) && ::IsValid(Character) && ::IsValid(Definition) && !Character->IsDead();
}

bool FEvacAIAgent::IsWalking() const
{
	return Controller->GetMoveStatus() == EPathFollowingStatus::Moving;
}

bool FEvacAIAgent::IsWalkingTo(const AActor* Goal) const
{
	const UPathFollowingComponent* Path = Controller->GetPathFollowingComponent();
	return IsWalking() && ::IsValid(Path) && Path->GetMoveGoal() == Goal;
}

bool FEvacAIAgent::IsWalkingToward(const AActor* Goal) const
{
	if (IsWalkingTo(Goal))
	{
		return true;
	}
	// How far from the goal the nearest walkable ground may be, cm. A little more than the search extent of WalkToward.
	constexpr float GroundReach = 600.f;
	const UPathFollowingComponent* Path = Controller->GetPathFollowingComponent();
	return IsWalking()
		&& ::IsValid(Path)
		&& ::IsValid(Goal)
		&& Path->GetMoveGoal() == nullptr
		&& FVector::Dist2D(Path->GetPathDestination(), Goal->GetActorLocation()) <= GroundReach;
}

bool FEvacAIAgent::WalkToward(AActor* Goal, const float Acceptance) const
{
	if (!::IsValid(Goal))
	{
		return false;
	}
	const EPathFollowingRequestResult::Type Result = Controller->MoveToActor(Goal, Acceptance, /*bStopOnOverlap=*/false);
	if (Result != EPathFollowingRequestResult::Failed)
	{
		return Result == EPathFollowingRequestResult::AlreadyAtGoal;
	}
	// Search extent for walkable ground around the goal, cm.
	const FVector SearchExtent(400.f, 400.f, 400.f);
	return WalkToNearestGround(Goal->GetActorLocation(), SearchExtent, Acceptance);
}

bool FEvacAIAgent::WalkToNearestGround(const FVector& Goal, const FVector& SearchExtent, const float Acceptance) const
{
	FVector Ground = Goal;
	FNavLocation OnNavigation;
	const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Controller->GetWorld());
	if (::IsValid(Navigation) && Navigation->ProjectPointToNavigation(Goal, OnNavigation, SearchExtent))
	{
		Ground = OnNavigation.Location;
	}
	const EPathFollowingRequestResult::Type Result = Controller->MoveToLocation(Ground, Acceptance, /*bStopOnOverlap=*/false);
	if (Result == EPathFollowingRequestResult::Failed)
	{
		// No path from here means that the character itself is off the navmesh.
		StepOntoNavigation();
	}
	return Result == EPathFollowingRequestResult::AlreadyAtGoal;
}

void FEvacAIAgent::StepOntoNavigation() const
{
	constexpr float SpotAcceptance = 20.f;
	// Search extent around the character, cm.
	const FVector SpotExtent(500.f, 500.f, 300.f);
	FNavLocation Nearest;
	const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Controller->GetWorld());
	if (::IsValid(Navigation) && Navigation->ProjectPointToNavigation(Character->GetActorLocation(), Nearest, SpotExtent))
	{
		Controller->MoveToLocation(Nearest.Location, SpotAcceptance, /*bStopOnOverlap=*/false, /*bUsePathfinding=*/false);
	}
}

AEvacBotController* FEvacAIAgent::GetBotController() const
{
	return Cast<AEvacBotController>(Controller);
}

AEvacSurvivorCharacter* FEvacAIAgent::GetBot() const
{
	return Cast<AEvacSurvivorCharacter>(Character);
}

bool FEvacAIAgent::HasTag(const FGameplayTag& Tag) const
{
	const UAbilitySystemComponent* ASC = Character->GetAbilitySystemComponent();
	return ::IsValid(ASC) && ASC->HasMatchingGameplayTag(Tag);
}

float FEvacAIAgent::GetAngleTo(const FVector& Point) const
{
	const FVector Facing = Character->GetActorForwardVector().GetSafeNormal2D();
	const FVector ToPoint = (Point - Character->GetActorLocation()).GetSafeNormal2D();
	return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Facing, ToPoint), -1.f, 1.f)));
}

bool FEvacAIAgent::HasLineOfFire(const AEvacCharacter* Target) const
{
	if (!::IsValid(Target) || (!Target->IsInVehicle() && !Target->IsHeadDown()))
	{
		return Controller->LineOfSightTo(Target);
	}
	// LineOfSightTo would be blocked by the vehicle's door, and it would see the top of the capsule of someone who has ducked
	// behind a wall.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacLineOfFire), /*bInTraceComplex=*/true, Character);
	Params.AddIgnoredActor(Target);
	Params.AddIgnoredActor(Target->GetCurrentVehicle());
	TArray<FVector, TInlineAllocator<2>> Points;
	Target->GetSightPoints(Points);
	return Points.ContainsByPredicate([this, &Params](const FVector& Point)
	{
		return !Character->GetWorld()->LineTraceTestByChannel(Character->GetPawnViewLocation(), Point, ECC_Visibility, Params);
	});
}

void FEvacSeatedRun::Tick(const FEvacAIAgent& Agent, const AEvacCharacter* Seated, const float Acceptance)
{
	constexpr double PathInterval = 0.4;
	// The run continues while the meeting point is within this distance of its goal, cm, or within this share of the remaining
	// distance.
	constexpr double LeastRoughness = 150.0;
	constexpr double RoughShare = 0.15;
	// Search extent for reachable ground around the meeting point and the seat, cm.
	const FVector PlaceExtent(300.f, 300.f, 200.f);
	if (!Agent.IsValid() || !IsValid(Seated))
	{
		return;
	}
	const double Now = Agent.Controller->GetWorld()->GetTimeSeconds();
	const FVector Here = Agent.Character->GetActorLocation();
	const FVector SeatAt = Seated->GetActorLocation();
	const AActor* Vehicle = Seated->GetCurrentVehicle();
	const FVector Velocity = IsValid(Vehicle) ? Vehicle->GetVelocity() : FVector::ZeroVector;
	const float LongestLead = IsValid(Agent.EnemyDefinition) ? Agent.EnemyDefinition->VehicleLeadTime : 0.f;
	const float RunSpeed = Agent.Character->GetEvacMovement()->GetMaxSpeed();
	const FVector Meeting = FEvacVehicleRules::GetMeetingPoint(Here, RunSpeed, SeatAt, Velocity, LongestLead);

	const bool bRunning = Agent.IsWalking() && Agent.Controller->GetCurrentMoveRequestID().IsEquivalent(Move);
	const double Rough = FMath::Max(LeastRoughness, RoughShare * FVector::Dist2D(Meeting, Here));
	if (Now < NextPathTime || (bRunning && FVector::Dist2D(Meeting, Goal) < Rough))
	{
		return;
	}
	NextPathTime = Now + PathInterval;
	// The seat itself is inside the hole that the vehicle cuts in the navmesh. An attack from beside the vehicle still reaches
	// the occupant.
	const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Agent.Controller->GetWorld());
	if (!IsValid(Navigation))
	{
		return;
	}
	FNavLocation Reachable;
	const bool bReachable = Navigation->ProjectPointToNavigation(Meeting, Reachable, PlaceExtent)
		|| Navigation->ProjectPointToNavigation(SeatAt, Reachable, PlaceExtent);
	if (!bReachable || FVector::Dist2D(Reachable.Location, Here) <= Acceptance)
	{
		return;
	}
	const EPathFollowingRequestResult::Type Result = Agent.Controller->MoveToLocation(Reachable.Location, Acceptance,
		/*bStopOnOverlap=*/false);
	if (Result == EPathFollowingRequestResult::RequestSuccessful)
	{
		Goal = Meeting;
		Move = Agent.Controller->GetCurrentMoveRequestID();
	}
}

bool FEvacPatrolState::Start(AAIController* Controller)
{
	const FEvacAIAgent Agent(Controller);
	if (!Agent.IsValid() || !IsValid(Agent.EnemyDefinition))
	{
		return false;
	}
	bWalking = false;
	// Random, so that enemies that start together do not walk in step.
	WaitLeft = FMath::FRandRange(0.f, Agent.EnemyDefinition->PatrolWait);
	if (UEvacMovementComponent* Movement = Agent.Character->GetEvacMovement())
	{
		Movement->SetPathPace(Agent.EnemyDefinition->PatrolPace);
	}
	return true;
}

bool FEvacPatrolState::Tick(AAIController* Controller, const float DeltaTime)
{
	const FEvacAIAgent Agent(Controller);
	if (!Agent.IsValid() || !IsValid(Agent.EnemyDefinition))
	{
		return false;
	}
	if (bWalking)
	{
		if (Agent.IsWalking())
		{
			return true;
		}
		bWalking = false;
		WaitLeft = Agent.EnemyDefinition->PatrolWait;
	}
	WaitLeft -= DeltaTime;
	if (WaitLeft > 0.f)
	{
		return true;
	}

	constexpr float PointAcceptance = 50.f;
	// Delay before another try when no point can be reached, s.
	constexpr float RetryDelay = 1.f;
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Agent.Controller->GetWorld());
	FNavLocation Point;
	if (IsValid(Navigation)
		&& Navigation->GetRandomReachablePointInRadius(Agent.Controller->GetHomeLocation(), Agent.EnemyDefinition->PatrolRadius, Point)
		&& Agent.Controller->MoveToLocation(Point.Location, PointAcceptance) == EPathFollowingRequestResult::RequestSuccessful)
	{
		bWalking = true;
	}
	else
	{
		WaitLeft = RetryDelay;
	}
	return true;
}

void FEvacPatrolState::Stop(AAIController* Controller)
{
	if (!IsValid(Controller))
	{
		return;
	}
	Controller->StopMovement();
	const AEvacCharacter* Character = Cast<AEvacCharacter>(Controller->GetPawn());
	if (UEvacMovementComponent* Movement = IsValid(Character) ? Character->GetEvacMovement() : nullptr)
	{
		// The full stick input every AI moves with, see AEvacAIController::OnPossess.
		Movement->SetPathPace(1.f);
	}
}

bool FEvacSearchState::Start(AAIController* Controller, const float LookAroundTime)
{
	constexpr float PlaceAcceptance = 100.f;
	const FEvacAIAgent Agent(Controller);
	if (!Agent.IsValid())
	{
		return false;
	}
	LookLeft = LookAroundTime;
	NextTurn = 0.f;
	// The location may be off the navmesh, such as a shot heard from a roof. The searcher then looks around where it stands.
	bArrived = Agent.Controller->MoveToLocation(Agent.Controller->GetLastKnownTargetLocation(), PlaceAcceptance)
		!= EPathFollowingRequestResult::RequestSuccessful;
	return true;
}

TOptional<bool> FEvacSearchState::Tick(AAIController* Controller, const float TurnInterval, const float DeltaTime)
{
	const FEvacAIAgent Agent(Controller);
	if (!Agent.IsValid())
	{
		return false;
	}
	if (!bArrived)
	{
		if (Agent.IsWalking())
		{
			return {};
		}
		bArrived = true;
	}

	LookLeft -= DeltaTime;
	NextTurn -= DeltaTime;
	if (LookLeft <= 0.f)
	{
		Agent.Controller->StandDown();
		return true;
	}
	if (NextTurn <= 0.f)
	{
		// Maximum turn to either side, degrees.
		constexpr float WidestTurn = 120.f;
		constexpr float FocusDistance = 500.f;
		NextTurn = TurnInterval;
		const float Yaw = Agent.Character->GetActorRotation().Yaw + FMath::FRandRange(-WidestTurn, WidestTurn);
		Agent.Controller->SetFocalPoint(Agent.Character->GetActorLocation() + FRotator(0.f, Yaw, 0.f).Vector() * FocusDistance);
	}
	return {};
}

void FEvacSearchState::Stop(AAIController* Controller)
{
	if (!IsValid(Controller))
	{
		return;
	}
	Controller->StopMovement();
	// A focus on an actor means that a target turned up and the controller already faces it.
	if (!IsValid(Controller->GetFocusActor()))
	{
		Controller->ClearFocus(EAIFocusPriority::Gameplay);
	}
}
