#include "AI/EvacLeaderPaceTask.h"

#include "AI/EvacAIAgent.h"
#include "AI/EvacBotController.h"
#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "StateTreeExecutionContext.h"

EStateTreeRunStatus FEvacLeaderPaceTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	// The bot runs when it is farther than this from its player, cm.
	constexpr float LeftBehind = 600.f;
	const FEvacAIAgent Agent(Context.GetInstanceData(*this).AIController);
	const AEvacBotController* Controller = Agent.GetBotController();
	if (!Agent.IsValid() || !IsValid(Controller))
	{
		return EStateTreeRunStatus::Running;
	}
	// In a walk zone a sprint request means running. Outside one it does nothing, because the bot's weapon does not allow
	// sprinting.
	UEvacMovementComponent* Movement = Agent.Character->GetEvacMovement();
	const AEvacSurvivorCharacter* Leader = Controller->GetLeader();
	bool bRun = false;
	if (Movement->IsInWalkZone() && IsValid(Leader))
	{
		bRun = IsValid(Controller->GetTarget())
			|| Leader->GetEvacMovement()->IsSprintRequested()
			|| FVector::Dist2D(Leader->GetActorLocation(), Agent.Character->GetActorLocation()) > LeftBehind;
	}
	Movement->SetSprintRequested(bRun);
	return EStateTreeRunStatus::Running;
}
