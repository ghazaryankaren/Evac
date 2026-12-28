#include "AI/EvacRideTask.h"

#include "AI/EvacAIAgent.h"
#include "AI/EvacBotController.h"
#include "AI/EvacBotMoves.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "EvacGameplayTags.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionComponent.h"
#include "Interaction/EvacInteractionDefinition.h"
#include "StateTreeExecutionContext.h"
#include "Vehicle/EvacRideable.h"

namespace
{
	/** Returns the door the bot can get in through now, null when there is no seat for it. */
	UEvacInteractableComponent* FindFreeDoor(const AEvacCharacter* Bot, const IEvacRideable* Ride)
	{
		UEvacInteractableComponent* Door = Ride->GetPassengerDoor();
		const bool bCanGetIn = Ride->HasSeatFor(Bot) && IsValid(Door) && IsValid(Door->GetDefinition());
		return bCanGetIn ? Door : nullptr;
	}

	/**
	 * Walks to the walkable ground nearest to the door, and repaths once the door has moved. Returns true if the bot is already
	 * there.
	 */
	bool WalkToDoor(const FEvacAIAgent& InAgent, const FVector& InDoorAt, FEvacRideTaskInstanceData& OutData)
	{
		constexpr float DoorAcceptance = 10.f;
		if (InAgent.IsWalking() && FVector::Dist2D(OutData.MoveGoal, InDoorAt) <= OutData.RepathDistance)
		{
			return false;
		}
		OutData.MoveGoal = InDoorAt;
		return InAgent.WalkToNearestGround(InDoorAt, OutData.DoorSearchExtent, DoorAcceptance);
	}

	/**
	 * The vehicle may refuse, because it is too fast or there is no room beside it. A helicopter that is leaving refuses too, and the
	 * bot flies away with it.
	 */
	void GetOut(const FEvacAIAgent& Agent)
	{
		AEvacSurvivorCharacter* Bot = Agent.GetBot();
		if (!IsValid(Agent.GetBotController()) || !IsValid(Bot))
		{
			return;
		}
		if (IEvacRideable* Ride = Cast<IEvacRideable>(Bot->GetCurrentVehicle()))
		{
			// Get out on the side from which the bot can reach the player: a parked vehicle may cut the street in two.
			const AEvacSurvivorCharacter* Leader = Agent.GetBotController()->GetLeader();
			const bool bLeaderOnFoot = IsValid(Leader) && !Leader->IsInVehicle();
			const FVector LeaderAt = bLeaderOnFoot ? Leader->GetActorLocation() : FVector::ZeroVector;
			Ride->LetOut(Bot, bLeaderOnFoot ? &LeaderAt : nullptr);
		}
	}

	/** Keeps the bot in its player's vehicle and gets it out of any other. */
	void Sit(const FEvacAIAgent& InAgent, const AActor* InLeaderVehicle, const float InDeltaTime, FEvacRideTaskInstanceData& OutData)
	{
		if (InAgent.Character->GetCurrentVehicle() == InLeaderVehicle)
		{
			// The first attempt to get out must not wait for the pause after getting in.
			OutData.RetryLeft = 0.f;
			return;
		}
		OutData.RetryLeft -= InDeltaTime;
		if (OutData.RetryLeft <= 0.f)
		{
			GetOut(InAgent);
			OutData.RetryLeft = UE::Evac::BotMoves::HoldRetryTime;
		}
	}
}

EStateTreeRunStatus FEvacRideTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& Data = Context.GetInstanceData(*this);
	const FEvacAIAgent Agent(Data.AIController);
	if (!Agent.IsValid() || !IsValid(Agent.GetBotController()))
	{
		return EStateTreeRunStatus::Failed;
	}
	const AEvacSurvivorCharacter* Leader = Agent.GetBotController()->GetLeader();
	const AActor* LeaderVehicle = IsValid(Leader) ? Leader->GetCurrentVehicle() : nullptr;
	if (Agent.Character->IsInVehicle())
	{
		Sit(Agent, LeaderVehicle, DeltaTime, Data);
		return EStateTreeRunStatus::Running;
	}
	const IEvacRideable* Ride = IsValid(LeaderVehicle) ? Cast<IEvacRideable>(LeaderVehicle) : nullptr;
	if (Ride == nullptr)
	{
		return EStateTreeRunStatus::Succeeded;
	}
	UEvacInteractableComponent* Door = FindFreeDoor(Agent.Character, Ride);
	if (!IsValid(Door))
	{
		// No seat for the bot: it waits by the vehicle.
		return EStateTreeRunStatus::Running;
	}
	const FVector DoorAt = Door->GetComponentLocation();
	Agent.Controller->SetFocalPoint(DoorAt);
	Data.RetryLeft -= DeltaTime;
	const float Range = Door->GetDefinition()->Range;
	const float Distance = FVector::Dist2D(DoorAt, Agent.Character->GetActorLocation());
	if (Distance > Range * Data.RangeShare)
	{
		// If the walkable ground ends farther from the door than that, the bot uses the door from where the ground ends, within
		// the door's full range.
		const bool bAtNearestGround = WalkToDoor(Agent, DoorAt, Data);
		if (!bAtNearestGround || Distance > Range)
		{
			return EStateTreeRunStatus::Running;
		}
	}
	if (Agent.IsWalking())
	{
		Agent.Controller->StopMovement();
	}
	// An interaction that did not start is retried shortly.
	AEvacSurvivorCharacter* Bot = Agent.GetBot();
	if (IsValid(Bot) && !Agent.HasTag(UE::Evac::GameplayTags::State_Interacting) && Data.RetryLeft <= 0.f)
	{
		Bot->GetInteraction()->StartInteractWith(Door);
		Data.RetryLeft = UE::Evac::BotMoves::HoldRetryTime;
	}
	return EStateTreeRunStatus::Running;
}

void FEvacRideTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	const FEvacAIAgent Agent(Context.GetInstanceData(*this).AIController);
	if (!IsValid(Agent.GetBotController()) || !IsValid(Agent.GetBot()))
	{
		return;
	}
	Agent.Controller->StopMovement();
	Agent.Controller->ClearFocus(EAIFocusPriority::Gameplay);
	// Needed when a player takes over the bot's survivor, which stops the tree.
	GetOut(Agent);
}
