#include "AI/EvacFollowTask.h"

#include "AI/EvacAIAgent.h"
#include "AI/EvacBotController.h"
#include "AI/EvacBotDefinition.h"
#include "AI/EvacBotMoves.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Navigation/PathFollowingComponent.h"
#include "StateTreeExecutionContext.h"

EStateTreeRunStatus FEvacFollowTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	const FInstanceDataType& Data = Context.GetInstanceData(*this);
	const FEvacAIAgent Agent(Data.AIController);
	const UEvacBotDefinition* Bot = Agent.IsValid() ? Cast<UEvacBotDefinition>(Agent.Definition) : nullptr;
	if (!IsValid(Bot) || !IsValid(Agent.GetBotController()))
	{
		return EStateTreeRunStatus::Failed;
	}
	AEvacSurvivorCharacter* Leader = Agent.GetBotController()->GetLeader();
	if (!IsValid(Leader))
	{
		// No player is in the game yet: the bot waits.
		return EStateTreeRunStatus::Running;
	}
	const float Distance = FVector::Dist2D(Leader->GetActorLocation(), Agent.Character->GetActorLocation());
	if (UE::Evac::BotMoves::GiveWayToLeader(Agent, Leader))
	{
		return EStateTreeRunStatus::Running;
	}
	// When the player comes toward the bot, it waits instead of walking into them.
	const bool bLeaderComing = UE::Evac::BotMoves::IsLeaderComing(Leader, Agent.Character);
	const bool bWalkingToLeader = Agent.IsWalkingTo(Leader);
	if (Distance > Bot->FollowDistance && !bLeaderComing)
	{
		if (!bWalkingToLeader)
		{
			const float Acceptance = UE::Evac::BotMoves::GetFollowAcceptance(Leader, Agent.Character);
			const EPathFollowingRequestResult::Type Result = Agent.Controller->MoveToActor(Leader, Acceptance, /*bStopOnOverlap=*/false);
			if (Result == EPathFollowingRequestResult::Failed)
			{
				// The bot may be standing on ground that a parked vehicle has cut out of the navmesh. Back on the navmesh, it can
				// find a path again.
				Agent.StepOntoNavigation();
			}
		}
	}
	else if (bWalkingToLeader && (bLeaderComing || Distance < UE::Evac::BotMoves::GetRoomFor(Leader, Agent.Character)))
	{
		// Only the walk to the player ends here: a walk out of their way continues.
		Agent.Controller->StopMovement();
	}
	return EStateTreeRunStatus::Running;
}

void FEvacFollowTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	if (AAIController* Controller = Context.GetInstanceData(*this).AIController)
	{
		Controller->StopMovement();
	}
}
