#include "AI/EvacReviveTask.h"

#include "AI/EvacAIAgent.h"
#include "AI/EvacBotController.h"
#include "AI/EvacBotMoves.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "EvacGameplayTags.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionComponent.h"
#include "Interaction/EvacInteractionDefinition.h"
#include "StateTreeExecutionContext.h"

EStateTreeRunStatus FEvacReviveTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	constexpr float TeammateAcceptance = 10.f;
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	const FEvacAIAgent Agent(Data.AIController);
	if (!Agent.IsValid() || !IsValid(Agent.GetBotController()))
	{
		return EStateTreeRunStatus::Failed;
	}
	AEvacSurvivorCharacter* Fallen = Agent.GetBotController()->FindFallenTeammate();
	UEvacInteractableComponent* Spot = IsValid(Fallen) ? Fallen->GetReviveSpot() : nullptr;
	if (!IsValid(Spot) || !IsValid(Spot->GetDefinition()))
	{
		// Nobody is left to revive.
		return EStateTreeRunStatus::Succeeded;
	}
	if (Fallen != Data.Fallen)
	{
		Data.Fallen = Fallen;
		Data.RetryLeft = 0.f;
	}
	Agent.Controller->SetFocus(Fallen);
	Data.RetryLeft -= DeltaTime;

	const float Range = Spot->GetDefinition()->Range;
	const float Distance = FVector::Dist2D(Spot->GetComponentLocation(), Agent.Character->GetActorLocation());
	if (Distance > Range * Data.RangeShare)
	{
		// A parked vehicle cuts the ground around it out of the navmesh, so no path leads to a body beside it. The bot then goes
		// to the nearest walkable ground and revives from there, within the full range of the revive.
		const bool bAtNearestGround = !Agent.IsWalkingToward(Fallen) && Agent.WalkToward(Fallen, TeammateAcceptance);
		if (!bAtNearestGround || Distance > Range)
		{
			return EStateTreeRunStatus::Running;
		}
	}
	if (Agent.IsWalking())
	{
		Agent.Controller->StopMovement();
	}
	// The hold runs until the revive completes. If it did not start, because the server refused it or another teammate is already
	// reviving, the bot retries shortly.
	AEvacSurvivorCharacter* Bot = Agent.GetBot();
	if (IsValid(Bot) && !Agent.HasTag(UE::Evac::GameplayTags::State_Interacting) && Data.RetryLeft <= 0.f)
	{
		Bot->GetInteraction()->StartInteractWith(Spot);
		Data.RetryLeft = UE::Evac::BotMoves::HoldRetryTime;
	}
	return EStateTreeRunStatus::Running;
}

void FEvacReviveTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	const FEvacAIAgent Agent(Data.AIController);
	if (IsValid(Agent.Controller))
	{
		Agent.Controller->StopMovement();
		if (Agent.Controller->GetFocusActor() == Data.Fallen)
		{
			Agent.Controller->ClearFocus(EAIFocusPriority::Gameplay);
		}
	}
	if (AEvacSurvivorCharacter* Bot = Agent.GetBot(); IsValid(Bot) && Agent.HasTag(UE::Evac::GameplayTags::State_Interacting))
	{
		// The tree pulled the bot away during the hold, such as to an enemy close by, so it releases the input.
		Bot->GetInteraction()->StopInteract();
	}
	Data.Fallen = nullptr;
}
