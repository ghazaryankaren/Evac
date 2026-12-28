#include "AI/EvacBotMoves.h"

#include "AI/EvacAIAgent.h"
#include "AI/EvacBotController.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Evac.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionDefinition.h"
#include "Interaction/EvacInteractionSubsystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationData.h"
#include "NavigationSystem.h"

namespace UE::Evac::BotMoves
{
	FVector GetLeaderDirection(const AEvacSurvivorCharacter* Leader)
	{
		if (!IsValid(Leader))
		{
			return FVector::ZeroVector;
		}
		// The server gets the stick input as the acceleration in each move.
		const UCharacterMovementComponent* Move = Leader->GetCharacterMovement();
		const FVector Push = IsValid(Move) ? Move->GetCurrentAcceleration().GetSafeNormal2D() : FVector::ZeroVector;
		return Push.IsNearlyZero() ? Leader->GetVelocity().GetSafeNormal2D() : Push;
	}

	bool IsLeaderComing(const AEvacSurvivorCharacter* Leader, const AEvacCharacter* Bot)
	{
		// Below this speed the leader is only shuffling in place, cm/s.
		constexpr float LeastSpeed = 50.f;
		if (!IsValid(Leader) || !IsValid(Bot))
		{
			return false;
		}
		const FVector ToBot = (Bot->GetActorLocation() - Leader->GetActorLocation()).GetSafeNormal2D();
		return Leader->GetVelocity().Size2D() > LeastSpeed && FVector::DotProduct(GetLeaderDirection(Leader), ToBot) > 0.5f;
	}

	float GetRoomFor(const AEvacSurvivorCharacter* Leader, const AEvacCharacter* Bot)
	{
		// The bot is behind the view when the cosine between the view and the direction to the bot is below this.
		constexpr float BehindCosine = -0.7f;
		if (!IsValid(Leader) || !IsValid(Bot))
		{
			return BotRoom::Min;
		}
		const FVector View = FRotator(0.f, Leader->GetBaseAimRotation().Yaw, 0.f).Vector();
		const FVector ToBot = (Bot->GetActorLocation() - Leader->GetActorLocation()).GetSafeNormal2D();
		return FVector::DotProduct(View, ToBot) < BehindCosine ? BotRoom::Behind : BotRoom::Min;
	}

	float GetFollowAcceptance(const AEvacSurvivorCharacter* Leader, const AEvacCharacter* Bot)
	{
		constexpr float LeastAcceptance = 50.f;
		if (!IsValid(Leader))
		{
			return LeastAcceptance;
		}
		return FMath::Max(GetRoomFor(Leader, Bot) - Leader->GetCapsuleComponent()->GetScaledCapsuleRadius(), LeastAcceptance);
	}

	bool IsPathOpen(const FNavigationPath& Path, const AEvacCharacter* Walker)
	{
		// Capsule swept along the path, cm. Thinner and shorter than a person, so that edges and steps do not block it.
		constexpr float SweepRadius = 30.f;
		constexpr float SweepHalfHeight = 60.f;
		constexpr float SweepHeight = 100.f;
		if (!IsValid(Walker))
		{
			return false;
		}
		const UWorld* World = Walker->GetWorld();
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacGiveWayPath), /*bInTraceComplex=*/false, Walker);
		// People move away, so only the world counts.
		FCollisionResponseParams Responses(ECR_Block);
		Responses.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
		const FCollisionShape Shape = FCollisionShape::MakeCapsule(SweepRadius, SweepHalfHeight);
		const FVector Up(0.f, 0.f, SweepHeight);
		const TArray<FNavPathPoint>& Points = Path.GetPathPoints();
		for (int32 Index = 1; Index < Points.Num(); ++Index)
		{
			FHitResult Block;
			const FVector From = Points[Index - 1].Location + Up;
			const FVector To = Points[Index].Location + Up;
			if (World->SweepSingleByChannel(Block, From, To, FQuat::Identity, ECC_Pawn, Shape, Params, Responses))
			{
				return false;
			}
		}
		return true;
	}

	float GetDistanceToWay(const FVector& Place, const FVector& From, const FVector& To)
	{
		const FVector Flat(1.0, 1.0, 0.0);
		return FMath::PointDistToSegment(Place * Flat, From * Flat, To * Flat);
	}

	const UEvacInteractableComponent* FindThingInWay(const AEvacSurvivorCharacter* InLeader, const FVector& InPlace, const float InRoom,
		FVector& OutSpot)
	{
		// Things farther than this from the leader do not matter yet, cm.
		constexpr float LeaderNear = 800.f;
		// A thing this much higher or lower than the place is on another floor, cm.
		constexpr double OtherFloor = 250.0;
		if (!IsValid(InLeader))
		{
			return nullptr;
		}
		const FVector LeaderAt = InLeader->GetActorLocation();
		const UEvacInteractionSubsystem* Things = UEvacInteractionSubsystem::Get(InLeader);
		if (!IsValid(Things))
		{
			return nullptr;
		}
		for (const TWeakObjectPtr<UEvacInteractableComponent>& Entry : Things->GetInteractables())
		{
			const UEvacInteractableComponent* Thing = Entry.Get();
			const UEvacInteractionDefinition* Use = IsValid(Thing) ? Thing->GetDefinition() : nullptr;
			if (!IsValid(Use) || !Use->HasUseSpot())
			{
				continue;
			}
			const bool bNeedsSpot = Use->bWalkToUseSpot || Use->IsHold();
			if (!bNeedsSpot
				|| FVector::DistSquared(Thing->GetComponentLocation(), LeaderAt) > FMath::Square(LeaderNear)
				|| FMath::Abs(Thing->GetComponentLocation().Z - InPlace.Z) > OtherFloor
				|| !Thing->IsAvailableTo(InLeader)
				|| Thing->GetSideOf(InPlace) != Thing->GetSideOf(LeaderAt))
			{
				continue;
			}
			float Yaw = 0.f;
			if (!Thing->TryGetUseSpot(InLeader, OutSpot, Yaw))
			{
				continue;
			}
			const bool bOnSpot = FVector::Dist2D(InPlace, OutSpot) < InRoom;
			const bool bLeaderGoesThere = Thing->GetCurrentUser() == InLeader;
			if (bOnSpot || (bLeaderGoesThere && GetDistanceToWay(InPlace, LeaderAt, OutSpot) < BotRoom::OffWayToSpot))
			{
				return Thing;
			}
		}
		return nullptr;
	}

	FString DescribeGiveWay(const FGiveWayNeed& Need)
	{
		if (IsValid(Need.Thing))
		{
			return FString::Printf(TEXT("at the use spot of %s"), *GetNameSafe(Need.Thing->GetOwner()));
		}
		if (Need.bPressed)
		{
			return FString(TEXT("pressed"));
		}
		return FString(Need.bComing ? TEXT("coming") : TEXT("too near"));
	}

	/** Has inline room for all the places that GetPlacesOutOfWay can return. */
	using FPlacesOutOfWay = TArray<FVector, TInlineAllocator<12>>;

	FPlacesOutOfWay GetPlacesOutOfWay(const FGiveWayNeed& Need)
	{
		// The numbers below are distances, cm.
		FPlacesOutOfWay Places;
		if (IsValid(Need.Thing))
		{
			// Beside the object along its wall, first on the side away from the leader, then back from it, past the leader.
			const FVector Back = (Need.UseSpot - Need.Thing->GetComponentLocation()).GetSafeNormal2D();
			const FVector Along(-Back.Y, Back.X, 0.f);
			const FVector Free = FVector::DotProduct(Need.LeaderAt - Need.UseSpot, Along) > 0.f ? -Along : Along;
			Places = {
				Need.UseSpot + Free * 230.f,
				Need.UseSpot - Free * 230.f,
				Need.LeaderAt + Back * 450.f,
				Need.LeaderAt + Back * 300.f,
				Need.UseSpot + Back * 300.f + Free * 150.f,
				Need.UseSpot + Back * 300.f - Free * 150.f,
				Need.UseSpot + Back * 600.f,
			};
			return Places;
		}
		const FVector Near = FVector::DotProduct(Need.BotAt - Need.LeaderAt, Need.Side) >= 0.f ? Need.Side : -Need.Side;
		// To the side.
		Places = { Need.BotAt + Near * 150.f, Need.BotAt - Near * 150.f };
		// Straight ahead.
		Places.Append({ Need.BotAt + Need.Ahead * 350.f, Need.BotAt + Need.Ahead * 500.f, Need.BotAt + Need.Ahead * 650.f });
		// Around a corner.
		Places.Append({
			Need.BotAt + (Need.Ahead + Near).GetSafeNormal() * 400.f,
			Need.BotAt + (Need.Ahead - Near).GetSafeNormal() * 400.f,
		});
		if (Need.bPressed || Need.bComing)
		{
			// Out of a dead end, past the leader.
			Places.Append({ Need.LeaderAt - Need.Ahead * 450.f, Need.LeaderAt - Need.Ahead * 300.f });
		}
		return Places;
	}

	bool IsOutOfWay(const FGiveWayNeed& Need, const FVector& Place)
	{
		// Least distance to the side of the leader's line, cm. A 1.4 m corridor never has that much room.
		constexpr float ClearOfLine = 110.f;
		// Least distance ahead of where the bot stands now, cm.
		constexpr float FartherOn = 150.f;
		if (IsValid(Need.Thing))
		{
			return GetDistanceToWay(Place, Need.LeaderAt, Need.UseSpot) >= BotRoom::OffWayToSpot;
		}
		const FVector Off = Place - Need.LeaderAt;
		const float AlongNow = FVector::DotProduct(Need.BotAt - Need.LeaderAt, Need.Ahead);
		return FMath::Abs(FVector::DotProduct(Off, Need.Side)) >= ClearOfLine
			|| FVector::DotProduct(Off, Need.Ahead) >= AlongNow + FartherOn
			|| FVector::DotProduct(Off, Need.Ahead) <= -BotRoom::Press;
	}

	bool ContinueGivingWay(const FEvacAIAgent& Agent, const AEvacSurvivorCharacter* Leader, const float Distance)
	{
		// If the leader holds the bot up for longer than this, the two pass through each other, s.
		constexpr double HeldTime = 0.7;
		// Below this speed the bot counts as held up, cm/s.
		constexpr float HeldSpeed = 30.f;
		FEvacGiveWayState& State = Agent.GetBotController()->GetGiveWayState();
		const double Now = Agent.Character->GetWorld()->GetTimeSeconds();
		const bool bWalkingAside = Agent.IsWalking() && !Agent.IsWalkingTo(Leader);
		if (Now < State.Until && bWalkingAside)
		{
			const bool bHeldByLeader = Now - State.Since > HeldTime
				&& Distance < BotRoom::Press
				&& Agent.Character->GetVelocity().Size2D() < HeldSpeed;
			if (bHeldByLeader)
			{
				Agent.GetBotController()->LetLeaderThrough(BotRoom::LetThroughTime);
			}
			return true;
		}
		if (State.Until > 0.0 && Now >= State.Until && bWalkingAside)
		{
			// Time is up and the bot has not arrived: the old move must not keep pushing it.
			Agent.Controller->StopMovement();
		}
		State.Until = -1.0;
		return false;
	}

	bool WalkOutOfWay(const FEvacAIAgent& Agent, const AEvacSurvivorCharacter* Leader, const FGiveWayNeed& Need)
	{
		// Delay before the next search when no place was found, s.
		constexpr double RetryInterval = 0.5;
		constexpr float PlaceAcceptance = 30.f;
		// A path longer than this multiple of the straight distance, plus a margin in cm, would lead through other rooms.
		constexpr float LongestWalkShare = 1.5f;
		constexpr float LongestWalkMargin = 100.f;
		// Search extent for projecting a place onto the navmesh, cm.
		const FVector NewPlaceExtent(100.f, 100.f, 200.f);

		UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Agent.Character->GetWorld());
		const FNavAgentProperties& Walker = Agent.Character->GetNavAgentPropertiesRef();
		const ANavigationData* NavData = IsValid(Nav) ? Nav->GetNavDataForProps(Walker, Need.BotAt) : nullptr;
		FNavLocation From;
		if (!IsValid(NavData) || !Nav->ProjectPointToNavigation(Need.BotAt, From, AEvacAIController::OwnPlaceExtent, NavData))
		{
			return false;
		}
		FEvacGiveWayState& State = Agent.GetBotController()->GetGiveWayState();
		const double Now = Agent.Character->GetWorld()->GetTimeSeconds();
		for (const FVector& Place : GetPlacesOutOfWay(Need))
		{
			FNavLocation Spot;
			if (!Nav->ProjectPointToNavigation(Place, Spot, NewPlaceExtent, NavData))
			{
				continue;
			}
			FVector OtherSpot;
			if (!IsOutOfWay(Need, Spot.Location)
				|| FVector::Dist2D(Spot.Location, Need.LeaderAt) < BotRoom::Press
				|| IsValid(FindThingInWay(Leader, Spot.Location, BotRoom::OffUseSpot, OtherSpot)))
			{
				continue;
			}
			const FPathFindingResult Path = Nav->FindPathSync(FPathFindingQuery(Agent.Controller, *NavData, From.Location, Spot.Location));
			if (!Path.IsSuccessful()
				|| Path.IsPartial()
				|| Path.Path->GetLength() > LongestWalkShare * FVector::Dist(From.Location, Spot.Location) + LongestWalkMargin
				|| !IsPathOpen(*Path.Path, Agent.Character))
			{
				continue;
			}
			const EPathFollowingRequestResult::Type Result = Agent.Controller->MoveToLocation(Spot.Location, PlaceAcceptance,
				/*bStopOnOverlap=*/false, /*bUsePathfinding=*/true, /*bProjectDestinationToNavigation=*/false);
			if (Result == EPathFollowingRequestResult::RequestSuccessful)
			{
				State.Since = Now;
				State.Until = Now + BotRoom::GiveWayTime;
				UE_LOG(LogEvac, Display, TEXT("EVAC_GIVEWAY %s: player %.0f cm off (%s), to %s"), *Agent.Character->GetName(),
					Need.Distance, *DescribeGiveWay(Need), *Spot.Location.ToCompactString());
				return true;
			}
		}
		State.NextTry = Now + RetryInterval;
		return false;
	}

	bool GiveWayToLeader(const FEvacAIAgent& Agent, const AEvacSurvivorCharacter* Leader)
	{
		// The leader counts as approaching the bot above this speed, cm/s.
		constexpr float ComingSpeed = 50.f;
		// The bot is too close only when it is inside its minimum distance by this much, cm.
		constexpr float RoomTolerance = 50.f;
		// Below this speed the leader counts as standing still, cm/s.
		constexpr float StandingSpeed = 10.f;
		if (!IsValid(Leader) || !IsValid(Agent.GetBotController()))
		{
			return false;
		}
		FEvacGiveWayState& State = Agent.GetBotController()->GetGiveWayState();
		if (Leader->IsDead())
		{
			// A fallen leader goes nowhere, and the bot stays by them.
			State.Until = -1.0;
			return false;
		}
		FGiveWayNeed Need;
		Need.BotAt = Agent.Character->GetActorLocation();
		Need.LeaderAt = Leader->GetActorLocation();
		Need.Distance = FVector::Dist2D(Need.BotAt, Need.LeaderAt);
		const FVector ToBot = (Need.BotAt - Need.LeaderAt).GetSafeNormal2D();
		const FVector LeaderDirection = GetLeaderDirection(Leader);
		const bool bTowardBot = FVector::DotProduct(LeaderDirection, ToBot) > 0.5f;
		Need.bPressed = Need.Distance < BotRoom::Press && bTowardBot;
		if (Need.bPressed)
		{
			Agent.GetBotController()->LetLeaderThrough(BotRoom::LetThroughTime);
		}
		if (ContinueGivingWay(Agent, Leader, Need.Distance))
		{
			return true;
		}
		if (Agent.Character->GetWorld()->GetTimeSeconds() < State.NextTry)
		{
			return false;
		}

		Need.bComing = Need.Distance < BotRoom::Min && bTowardBot && FVector::DotProduct(Leader->GetVelocity(), ToBot) > ComingSpeed;
		const bool bTooNear = Need.Distance < GetRoomFor(Leader, Agent.Character) - RoomTolerance
			&& Leader->GetVelocity().Size2D() < StandingSpeed
			&& !Agent.IsWalking();
		Need.Thing = FindThingInWay(Leader, Need.BotAt, BotRoom::OnUseSpot, Need.UseSpot);
		if (!Need.bPressed && !Need.bComing && !bTooNear && !IsValid(Need.Thing))
		{
			return false;
		}
		const bool bNoDirection = LeaderDirection.IsNearlyZero() || bTooNear;
		Need.Ahead = bNoDirection ? ToBot : LeaderDirection;
		Need.Side = FVector(-Need.Ahead.Y, Need.Ahead.X, 0.f);
		return WalkOutOfWay(Agent, Leader, Need);
	}
}
