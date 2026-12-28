#include "AI/EvacCatchUpTask.h"

#include "AI/EvacAIAgent.h"
#include "AI/EvacBotController.h"
#include "AI/EvacBotDefinition.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Evac.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "StateTreeExecutionContext.h"

namespace EvacCatchUp
{
	/** Search extent for projecting the player's location onto the navmesh. */
	const FVector LeaderPlaceExtent(200.f, 200.f, 300.f);
}

namespace
{
	bool HasWholeWay(const AEvacBotController* Controller, const FVector& Here, const AEvacSurvivorCharacter* Leader)
	{
		if (!IsValid(Controller) || !IsValid(Leader))
		{
			return false;
		}
		const FNavAgentProperties& Walker = Controller->GetNavAgentPropertiesRef();
		UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Controller->GetWorld());
		const ANavigationData* NavData = IsValid(Navigation) ? Navigation->GetNavDataForProps(Walker, Here) : nullptr;
		FNavLocation From;
		FNavLocation To;
		if (!IsValid(NavData)
			|| !Navigation->ProjectPointToNavigation(Here, From, AEvacAIController::OwnPlaceExtent, NavData)
			|| !Navigation->ProjectPointToNavigation(Leader->GetActorLocation(), To, EvacCatchUp::LeaderPlaceExtent, NavData))
		{
			return false;
		}
		const FPathFindingResult Way = Navigation->FindPathSync(FPathFindingQuery(Controller, *NavData, From.Location, To.Location));
		return Way.IsSuccessful() && !Way.IsPartial();
	}

	/** Teleports the bot to the navmesh near its player, out of their view if possible. Returns false if there is no such spot. */
	bool PutNear(AEvacBotController* Controller, AEvacSurvivorCharacter* Bot, const AEvacSurvivorCharacter* Leader, const float StoodFor)
	{
		// Search extent for walkable ground around a spot, cm.
		const FVector SpotExtent(100.f, 100.f, 300.f);
		// Gap above the ground, so that the bot does not start inside it, cm.
		constexpr float GroundGap = 5.f;
		constexpr float CentimetersInMeter = 100.f;
		if (!IsValid(Controller) || !IsValid(Bot) || !IsValid(Leader))
		{
			return false;
		}
		const FVector From = Bot->GetActorLocation();
		const FVector LeaderAt = Leader->GetActorLocation();
		const FNavAgentProperties& Walker = Controller->GetNavAgentPropertiesRef();
		UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Bot->GetWorld());
		const ANavigationData* NavData = IsValid(Navigation) ? Navigation->GetNavDataForProps(Walker, From) : nullptr;
		FNavLocation LeaderOnNavigation;
		if (!IsValid(NavData)
			|| !Navigation->ProjectPointToNavigation(LeaderAt, LeaderOnNavigation, EvacCatchUp::LeaderPlaceExtent, NavData))
		{
			return false;
		}
		// First behind the player's view, past the camera's 3 m boom. Closer or to the side only if there is no ground behind.
		const FVector Back = -FRotator(0.f, Leader->GetBaseAimRotation().Yaw, 0.f).Vector();
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Back);
		const FVector Offsets[] = {
			Back * 500.f,
			Back * 450.f + Side * 150.f,
			Back * 450.f - Side * 150.f,
			Back * 300.f,
			Side * 250.f,
			-Side * 250.f,
		};
		const float HalfHeight = Bot->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		for (const FVector& Offset : Offsets)
		{
			FNavLocation Spot;
			if (!Navigation->ProjectPointToNavigation(LeaderAt + Offset, Spot, SpotExtent, NavData))
			{
				continue;
			}
			// A complete path to the player means that the spot is not behind a wall or on a roof.
			const FPathFindingQuery Query(Controller, *NavData, Spot.Location, LeaderOnNavigation.Location);
			const FPathFindingResult Way = Navigation->FindPathSync(Query);
			if (!Way.IsSuccessful() || Way.IsPartial())
			{
				continue;
			}
			const FVector To = Spot.Location + FVector(0.f, 0.f, HalfHeight + GroundGap);
			if (Bot->TeleportTo(To, FRotator(0.f, (LeaderAt - To).GetSafeNormal2D().Rotation().Yaw, 0.f)))
			{
				Controller->StopMovement();
				UE_LOG(LogEvac, Log, TEXT("Bot %s left behind %.0f m from %s, standing for %.1f s: put %.0f m from them"),
					*Bot->GetName(), FVector::Dist2D(From, LeaderAt) / CentimetersInMeter, *Leader->GetName(), StoodFor,
					FVector::Dist2D(To, LeaderAt) / CentimetersInMeter);
				return true;
			}
		}
		return false;
	}
}

EStateTreeRunStatus FEvacCatchUpTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	// A bot that has moved less than this counts as standing still, cm.
	constexpr float StandingDistance = 100.f;
	// Delay before another try when no spot was found, s.
	constexpr float RetryDelay = 1.f;
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	const FEvacAIAgent Agent(Data.AIController);
	AEvacBotController* Controller = Agent.GetBotController();
	const UEvacBotDefinition* Definition = Agent.IsValid() ? Cast<UEvacBotDefinition>(Agent.Definition) : nullptr;
	if (!IsValid(Controller) || !IsValid(Definition))
	{
		return EStateTreeRunStatus::Running;
	}
	AEvacSurvivorCharacter* Bot = Agent.GetBot();
	const AEvacSurvivorCharacter* Leader = Controller->GetLeader();
	const FVector Here = Bot->GetActorLocation();
	// A fallen player counts too: a bot that is cut off could never come to revive them.
	const bool bLeftBehind = Definition->CatchUpDistance > 0.f
		&& IsValid(Leader)
		&& !Leader->IsInVehicle()
		&& !Bot->IsInVehicle()
		&& FVector::Dist2D(Leader->GetActorLocation(), Here) > Definition->CatchUpDistance;
	if (!bLeftBehind || FVector::Dist2D(Here, Data.Anchor) > StandingDistance)
	{
		Data.Anchor = Here;
		Data.StandingTime = 0.f;
		return EStateTreeRunStatus::Running;
	}
	Data.StandingTime += DeltaTime;
	if (Data.StandingTime < Definition->CatchUpDelay)
	{
		return EStateTreeRunStatus::Running;
	}
	if (HasWholeWay(Controller, Here, Leader))
	{
		// The bot can walk to the player and is standing still by choice, such as in a fight.
		Data.StandingTime = 0.f;
		return EStateTreeRunStatus::Running;
	}
	if (PutNear(Controller, Bot, Leader, Data.StandingTime))
	{
		Data.Anchor = Bot->GetActorLocation();
		Data.StandingTime = 0.f;
	}
	else
	{
		Data.StandingTime = Definition->CatchUpDelay - RetryDelay;
	}
	return EStateTreeRunStatus::Running;
}
