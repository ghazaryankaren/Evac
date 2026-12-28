#include "AI/EvacRangedAttackTask.h"

#include "AI/EvacAIAgent.h"
#include "AI/EvacAIController.h"
#include "AI/EvacBotController.h"
#include "AI/EvacBotDefinition.h"
#include "AI/EvacBotMoves.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacCombatTypes.h"
#include "Combat/EvacShotRules.h"
#include "Engine/World.h"
#include "EnvironmentQuery/EnvQuery.h"
#include "EnvironmentQuery/EnvQueryManager.h"
#include "EvacGameplayTags.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "StateTreeAsyncExecutionContext.h"
#include "StateTreeExecutionContext.h"
#include "World/EvacExplosiveBarrel.h"
#include "World/EvacMissionSubsystem.h"

namespace
{
	/** Whether the bot's player is in the line of fire from a place to the target. False without either. */
	bool IsLeaderInLine(const FVector& From, const AEvacSurvivorCharacter* Leader, const AActor* Target)
	{
		// Half the width of the line, cm: the player's capsule plus the rifle's spread.
		constexpr float Width = 60.f;
		if (!IsValid(Leader) || !IsValid(Target) || Leader->IsDead() || Leader->IsInVehicle())
		{
			return false;
		}
		return FEvacShotRules::IsInLine(From, Target->GetActorLocation(), Leader->GetActorLocation(), Width);
	}

	/**
	 * Walks around the target to a place where neither the player nor anything else is in the line of fire. Returns false if
	 * there is no such place nearby.
	 */
	bool StepOffLine(const FEvacAIAgent& Agent, const AEvacSurvivorCharacter* Leader, const AActor* Target)
	{
		constexpr float PlaceAcceptance = 30.f;
		// Search extent for projecting a place onto the navmesh, cm.
		const FVector PlaceExtent(60.f, 60.f, 250.f);
		if (!IsValid(Leader) || !IsValid(Target))
		{
			return false;
		}
		const FVector BotAt = Agent.Character->GetActorLocation();
		const FVector TargetAt = Target->GetActorLocation();
		const FVector Along = (TargetAt - BotAt).GetSafeNormal2D();
		const FVector Side(-Along.Y, Along.X, 0.f);
		// Stepping away from the player clears the line sooner.
		const FVector First = FVector::DotProduct(Leader->GetActorLocation() - BotAt, Side) > 0.f ? -Side : Side;
		const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Agent.Character->GetWorld());
		if (!IsValid(Nav))
		{
			return false;
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacBotOffLine), /*bInTraceComplex=*/false, Agent.Character);
		Params.AddIgnoredActor(Target);
		Params.AddIgnoredActor(Leader);
		const float Eyes = Agent.Character->GetPawnViewLocation().Z - BotAt.Z;
		for (const float Step : { 200.f, 350.f, 500.f })
		{
			for (const FVector& Direction : { First, -First })
			{
				FNavLocation Spot;
				// Move around the target instead of away from it, to keep the same distance.
				const FVector FromTarget = (BotAt + Direction * Step - TargetAt).GetSafeNormal2D();
				const FVector Goal = TargetAt + FromTarget * FVector::Dist2D(BotAt, TargetAt);
				if (!Nav->ProjectPointToNavigation(Goal, Spot, PlaceExtent))
				{
					continue;
				}
				const FVector Standing(Spot.Location.X, Spot.Location.Y, BotAt.Z);
				const FVector EyesThere = Standing + FVector(0.f, 0.f, Eyes);
				if (FVector::Dist2D(Standing, Leader->GetActorLocation()) < UE::Evac::BotMoves::BotRoom::Press
					|| IsLeaderInLine(Standing, Leader, Target)
					|| Agent.Character->GetWorld()->LineTraceTestByChannel(EyesThere, TargetAt, ECC_Visibility, Params))
				{
					continue;
				}
				if (Agent.Controller->MoveToLocation(Spot.Location, PlaceAcceptance) == EPathFollowingRequestResult::RequestSuccessful)
				{
					return true;
				}
			}
		}
		return false;
	}

	/** Whether a place is within the blast radius of a barrel that can still explode. False without a world. */
	bool IsByBarrel(const UWorld* World, const FVector& Place)
	{
		const UEvacMissionSubsystem* Mission = UEvacMissionSubsystem::Get(World);
		return IsValid(Mission) && Mission->GetBarrels().ContainsByPredicate([&Place](const AEvacExplosiveBarrel* Barrel)
		{
			return Barrel->IsDangerTo(Place);
		});
	}

	/** What a shooter's movement and trigger depend on this frame. Exists only on the stack during one tick. */
	struct FGunnerSituation
	{
		AEvacCharacter* Target = nullptr;

		/** The bot's data, null for an enemy. */
		const UEvacBotDefinition* Bot = nullptr;

		/** The player the bot follows, null for an enemy. */
		AEvacSurvivorCharacter* Leader = nullptr;

		/** To the target on the ground plane. */
		float Distance = 0.f;

		/** The eyes see the target, whether or not a shot would reach it. */
		bool bTargetSeen = false;

		/** The target is seen and nothing is in the line of fire. */
		bool bInSight = false;

		/** The target is in sight and closer than the shooter likes. */
		bool bTooClose = false;

		bool bAwayFromLeader = false;

		/** The bot's player has fallen some distance away, and the bot fights from where it stands. */
		bool bFightsFromHere = false;

		/** The bot's player stands between it and the target, so it does not shoot. */
		bool bLeaderInLine = false;
	};

	/** Returns an empty situation without a target. */
	FGunnerSituation AssessFight(const FEvacAIAgent& Agent, AEvacCharacter* Target, const float TooCloseShare)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(FEvacRangedAttackTask::AssessFight);
		// In a fight the bot may be up to this many times its follow distance away from its player.
		constexpr float FightDistanceShare = 1.5f;
		FGunnerSituation Fight;
		if (!IsValid(Target))
		{
			return Fight;
		}
		const FVector Here = Agent.Character->GetActorLocation();
		Fight.Target = Target;
		Fight.Bot = Cast<UEvacBotDefinition>(Agent.Definition);
		Fight.Leader = IsValid(Agent.GetBotController()) ? Agent.GetBotController()->GetLeader() : nullptr;
		Fight.Distance = FVector::Dist2D(Here, Target->GetActorLocation());
		Fight.bTargetSeen = Agent.Controller->IsTargetVisible();
		Fight.bInSight = Fight.bTargetSeen && Agent.HasLineOfFire(Target);
		Fight.bTooClose = Fight.bInSight && Fight.Distance < Agent.Definition->PreferredRange * TooCloseShare;
		if (IsValid(Fight.Leader))
		{
			const float ToLeader = FVector::Dist2D(Fight.Leader->GetActorLocation(), Here);
			Fight.bAwayFromLeader = ToLeader > Fight.Bot->FollowDistance * FightDistanceShare;
			// The query picks places around the player, so it would send the bot to a fallen player under fire.
			Fight.bFightsFromHere = Fight.bAwayFromLeader && Fight.bInSight && Fight.Leader->IsDead();
			Fight.bLeaderInLine = IsLeaderInLine(Here, Fight.Leader, Target);
		}
		return Fight;
	}

	/**
	 * Returns the best place that the shooter can walk to without passing too close to the target. There it would drop the walk to
	 * back off and then stay at that distance, next to the others who did the same. Without such a place returns the best of all.
	 *
	 * @param Places At least one, the best first.
	 */
	FVector ChoosePosition(const FEnvQueryResult& Places, const FEvacAIAgent& Agent, const AActor* Target, const float TooCloseShare)
	{
		if (IsValid(Target))
		{
			const FVector Here = Agent.Character->GetActorLocation();
			const FVector TargetAt = Target->GetActorLocation();
			const float TooClose = Agent.Definition->PreferredRange * TooCloseShare;
			for (int32 Index = 0; Index < Places.Items.Num(); ++Index)
			{
				const FVector Place = Places.GetItemAsLocation(Index);
				if (!FEvacShotRules::IsInLine(Here, Place, TargetAt, TooClose))
				{
					return Place;
				}
			}
		}
		return Places.GetItemAsLocation(0);
	}

	/**
	 * Stores the result for the task that ran the query, if its state is still active. An aborted query ends up here too, without
	 * a result.
	 */
	void OnPositionQueryFinished(const TSharedPtr<FEnvQueryResult> Result, const FStateTreeWeakExecutionContext WeakContext)
	{
		const FStateTreeStrongExecutionContext Context = WeakContext.MakeStrongExecutionContext();
		FEvacRangedAttackTaskInstanceData* Data = Context.GetInstanceDataPtr<FEvacRangedAttackTaskInstanceData>();
		if (Data == nullptr)
		{
			return;
		}
		Data->PositionQueryId = INDEX_NONE;
		const FEvacAIAgent Agent(Data->AIController);
		if (Agent.IsValid() && Result.IsValid() && Result->IsSuccessful() && Result->Items.Num() > 0)
		{
			Data->FoundPosition = ChoosePosition(*Result, Agent, Agent.Controller->GetTarget(), Data->TooCloseShare);
		}
	}

	/** Does nothing if a query is already running. */
	void StartPositionQuery(const FStateTreeExecutionContext& Context, const FEvacAIAgent& Agent,
		FEvacRangedAttackTaskInstanceData& OutData)
	{
		if (!IsValid(Agent.Definition->CombatPositionQuery) || OutData.PositionQueryId != INDEX_NONE)
		{
			return;
		}
		// The pawn is the querier, so the query's places are measured from where the character stands.
		FEnvQueryRequest Request(Agent.Definition->CombatPositionQuery, Agent.Character);
		OutData.PositionQueryId = Request.Execute(EEnvQueryRunMode::AllMatching,
			FQueryFinishedSignature::CreateStatic(&OnPositionQueryFinished, Context.MakeWeakExecutionContext()));
	}

	/**
	 * Runs the combat position query from time to time and starts walking to a new result. An enemy that does not see its target
	 * runs none: the query would give away where the target really is.
	 */
	void UpdateCombatPosition(const FStateTreeExecutionContext& InContext, const FEvacAIAgent& InAgent, const FGunnerSituation& InFight,
		FEvacRangedAttackTaskInstanceData& OutData, const float InDeltaTime)
	{
		// Longest wait for a new query while the target is out of sight, s.
		constexpr float BlindQueryDelay = 1.f;
		// A result closer than this is not worth walking to, cm.
		constexpr float LeastWalk = 100.f;
		constexpr float PositionAcceptance = 50.f;
		const bool bMayQuery = (InFight.bTargetSeen || IsValid(InFight.Bot)) && !InFight.bFightsFromHere;
		if (!InFight.bInSight && bMayQuery)
		{
			OutData.RepositionLeft = FMath::Min(OutData.RepositionLeft, BlindQueryDelay);
		}
		OutData.RepositionLeft -= InDeltaTime;
		if (OutData.RepositionLeft <= 0.f && bMayQuery)
		{
			StartPositionQuery(InContext, InAgent, OutData);
			OutData.RepositionLeft = InAgent.Definition->RepositionInterval;
		}
		if (!OutData.FoundPosition.IsSet())
		{
			return;
		}
		const FVector Position = OutData.FoundPosition.GetValue();
		OutData.FoundPosition.Reset();
		// A bot that can already shoot does not go next to a barrel that somebody may shoot at.
		const bool bBadPlace = InFight.bFightsFromHere
			|| (IsValid(InFight.Bot) && InFight.bInSight && IsByBarrel(InAgent.Character->GetWorld(), Position));
		if (!bBadPlace
			&& FVector::Dist2D(Position, InAgent.Character->GetActorLocation()) > LeastWalk
			&& InAgent.Controller->MoveToLocation(Position, PositionAcceptance) == EPathFollowingRequestResult::RequestSuccessful)
		{
			OutData.Move = EEvacGunnerMove::Reposition;
		}
	}

	/**
	 * Returns the move for this frame. The bot's player comes first: giving way to them and stepping aside for a clear shot start
	 * their own walks here.
	 */
	EEvacGunnerMove ChooseGunnerMove(const FEvacAIAgent& Agent, const FGunnerSituation& Fight, const EEvacGunnerMove Current)
	{
		// The target is too far beyond this share of the preferred range.
		constexpr float TooFarShare = 1.25f;
		const bool bRepositioning = Current == EEvacGunnerMove::Reposition && Agent.IsWalking() && !Fight.bTooClose;
		const bool bLeaderFar = Fight.bAwayFromLeader
			&& !Fight.bFightsFromHere
			&& !UE::Evac::BotMoves::IsLeaderComing(Fight.Leader, Agent.Character);
		if (IsValid(Fight.Leader) && UE::Evac::BotMoves::GiveWayToLeader(Agent, Fight.Leader))
		{
			// MoveGunner leaves the movement alone for Reposition, and the bot still shoots.
			return EEvacGunnerMove::Reposition;
		}
		if (bLeaderFar)
		{
			return EEvacGunnerMove::FollowLeader;
		}
		if (bRepositioning)
		{
			return EEvacGunnerMove::Reposition;
		}
		if (Fight.bLeaderInLine && Fight.bInSight && StepOffLine(Agent, Fight.Leader, Fight.Target))
		{
			return EEvacGunnerMove::Reposition;
		}
		// The bot never chases a target away from its player.
		const bool bOutOfRange = !Fight.bInSight || Fight.Distance > Agent.Definition->PreferredRange * TooFarShare;
		if (!IsValid(Fight.Bot) && bOutOfRange)
		{
			return EEvacGunnerMove::Approach;
		}
		return Fight.bTooClose ? EEvacGunnerMove::BackOff : EEvacGunnerMove::Hold;
	}

	/**
	 * Closes in on the target: runs to the vehicle of a seated one, follows one in sight, or goes to where it was last seen.
	 * bNewMove is true if the approach starts on this frame.
	 */
	void ApproachTarget(const FEvacAIAgent& Agent, const FGunnerSituation& Fight, const bool bNewMove, FEvacSeatedRun& OutRun)
	{
		// While the target is in sight, the approach ends at this share of the preferred range.
		constexpr float InRangeShare = 0.8f;
		// Otherwise it ends this close to where the target was last seen, cm.
		constexpr float PlaceAcceptance = 150.f;
		const float Acceptance = Fight.bInSight ? Agent.Definition->PreferredRange * InRangeShare : PlaceAcceptance;
		if (Fight.Target->IsInVehicle())
		{
			// No path leads to a seat: it is inside the hole that the vehicle cuts in the navmesh.
			OutRun.Tick(Agent, Fight.Target, Acceptance);
		}
		else if (!Fight.bTargetSeen)
		{
			// Go once to where the target was last seen. There the enemy waits until it forgets the target.
			const FVector LastKnown = Agent.Controller->GetLastKnownTargetLocation();
			const bool bFarFromPlace = FVector::Dist2D(LastKnown, Agent.Character->GetActorLocation()) > PlaceAcceptance;
			if (bFarFromPlace && (bNewMove || Agent.IsWalkingTo(Fight.Target)))
			{
				Agent.Controller->MoveToLocation(LastKnown, PlaceAcceptance, /*bStopOnOverlap=*/false);
			}
		}
		else if (bNewMove || !Agent.IsWalkingToward(Fight.Target))
		{
			Agent.WalkToward(Fight.Target, Acceptance);
		}
	}

	/** Walks one step of this length straight away from the target, if the navmesh has room there. */
	void BackOffFrom(const FEvacAIAgent& Agent, const AActor* Target, const float StepLength)
	{
		constexpr float StepAcceptance = 50.f;
		if (!IsValid(Target))
		{
			return;
		}
		const FVector Here = Agent.Character->GetActorLocation();
		const FVector Away = (Here - Target->GetActorLocation()).GetSafeNormal2D();
		UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Agent.Controller->GetWorld());
		FNavLocation Step;
		if (IsValid(Navigation) && Navigation->ProjectPointToNavigation(Here + Away * StepLength, Step))
		{
			Agent.Controller->MoveToLocation(Step.Location, StepAcceptance);
		}
	}

	/** Starts the walk for the chosen move unless it is already in progress. OutData still holds the move of the previous frame. */
	void MoveGunner(const FEvacAIAgent& Agent, const FGunnerSituation& Fight, FEvacRangedAttackTaskInstanceData& OutData,
		const EEvacGunnerMove Wanted)
	{
		const bool bNewMove = OutData.Move != Wanted;
		const bool bIdle = !Agent.IsWalking();
		switch (Wanted)
		{
		case EEvacGunnerMove::FollowLeader:
			if (bNewMove || !Agent.IsWalkingToward(Fight.Leader))
			{
				const float Acceptance = UE::Evac::BotMoves::GetFollowAcceptance(Fight.Leader, Agent.Character);
				Agent.WalkToward(Fight.Leader, Acceptance);
			}
			break;
		case EEvacGunnerMove::Approach:
			ApproachTarget(Agent, Fight, bNewMove, OutData.SeatedRun);
			break;
		case EEvacGunnerMove::BackOff:
			if (bNewMove || bIdle)
			{
				BackOffFrom(Agent, Fight.Target, OutData.BackOffStep);
			}
			break;
		case EEvacGunnerMove::Hold:
			if (bNewMove)
			{
				Agent.Controller->StopMovement();
			}
			break;
		case EEvacGunnerMove::Reposition:
			// falls through
		default:
			break;
		}
	}

	/** Fires in bursts while the target is in sight and in range and the body faces it. */
	void UpdateTrigger(const FEvacAIAgent& InAgent, const FGunnerSituation& InFight, FEvacRangedAttackTaskInstanceData& OutData,
		const float InDeltaTime)
	{
		const bool bCanShoot = InFight.bInSight
			&& !InFight.bLeaderInLine
			&& OutData.InSightTime >= InAgent.Definition->ReactionTime
			&& InFight.Distance <= InAgent.Definition->AttackRange
			&& InAgent.GetAngleTo(InFight.Target->GetActorLocation()) <= OutData.AimTolerance
			&& !InAgent.HasTag(UE::Evac::GameplayTags::State_Reloading)
			&& !InAgent.HasTag(UE::Evac::GameplayTags::State_GettingUp);
		if (!bCanShoot)
		{
			InAgent.Controller->SetAbilityInput(EEvacAbilityInputID::Attack, /*bDown=*/false);
			return;
		}
		if (InAgent.Controller->IsAbilityInputDown(EEvacAbilityInputID::Attack))
		{
			OutData.BurstLeft -= InDeltaTime;
			if (OutData.BurstLeft <= 0.f)
			{
				InAgent.Controller->SetAbilityInput(EEvacAbilityInputID::Attack, /*bDown=*/false);
				OutData.PauseLeft = OutData.BurstPause;
			}
			return;
		}
		OutData.PauseLeft -= InDeltaTime;
		if (OutData.PauseLeft <= 0.f)
		{
			InAgent.Controller->SetAbilityInput(EEvacAbilityInputID::Attack, /*bDown=*/true);
			OutData.BurstLeft = OutData.BurstTime;
		}
	}
}

EStateTreeRunStatus FEvacRangedAttackTask::EnterState(FStateTreeExecutionContext& Context,
	const FStateTreeTransitionResult& Transition) const
{
	constexpr float LongestFirstWait = 0.5f;
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	Data.BurstLeft = 0.f;
	Data.PauseLeft = 0.f;
	Data.InSightTime = 0.f;
	Data.Move = EEvacGunnerMove::Hold;
	// Random, so that enemies that spot the same target together do not all run their first query on the same frame.
	Data.RepositionLeft = FMath::FRandRange(0.f, LongestFirstWait);
	return FEvacAIAgent(Data.AIController).IsValid() ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FEvacRangedAttackTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	const FEvacAIAgent Agent(Data.AIController);
	if (!Agent.IsValid())
	{
		return EStateTreeRunStatus::Failed;
	}
	AEvacCharacter* Target = Agent.Controller->GetTarget();
	if (!IsValid(Target))
	{
		Agent.Controller->SetAbilityInput(EEvacAbilityInputID::Attack, /*bDown=*/false);
		return EStateTreeRunStatus::Running;
	}
	Agent.Controller->FaceTarget();

	const FGunnerSituation Fight = AssessFight(Agent, Target, Data.TooCloseShare);
	Data.InSightTime = Fight.bInSight ? Data.InSightTime + DeltaTime : 0.f;
	UpdateCombatPosition(Context, Agent, Fight, Data, DeltaTime);
	const EEvacGunnerMove Wanted = ChooseGunnerMove(Agent, Fight, Data.Move);
	MoveGunner(Agent, Fight, Data, Wanted);
	Data.Move = Wanted;
	UpdateTrigger(Agent, Fight, Data, DeltaTime);
	return EStateTreeRunStatus::Running;
}

void FEvacRangedAttackTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	UEnvQueryManager* Queries = UEnvQueryManager::GetCurrent(Context.GetOwner());
	if (Data.PositionQueryId != INDEX_NONE && IsValid(Queries))
	{
		Queries->AbortQuery(Data.PositionQueryId);
	}
	if (AEvacAIController* Controller = Cast<AEvacAIController>(Data.AIController))
	{
		Controller->SetAbilityInput(EEvacAbilityInputID::Attack, /*bDown=*/false);
		Controller->StopMovement();
	}
}
