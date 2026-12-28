#include "AI/EvacAIKnowsCondition.h"

#include "AI/EvacBotController.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "StateTreeExecutionContext.h"

bool FEvacAIKnowsCondition::TestCondition(FStateTreeExecutionContext& Context) const
{
	const FInstanceDataType& Data = Context.GetInstanceData(*this);
	const AEvacAIController* Controller = Cast<AEvacAIController>(Data.AIController);
	const AEvacBotController* BotController = Cast<AEvacBotController>(Controller);
	bool bKnows = false;
	if (IsValid(Controller))
	{
		switch (Data.Knows)
		{
		case EEvacAIKnows::Target:
			bKnows = IsValid(Controller->GetTarget());
			break;
		case EEvacAIKnows::Alarm:
			bKnows = Controller->IsAlerted();
			break;
		case EEvacAIKnows::TargetInSight:
			bKnows = IsValid(Controller->GetTarget()) && Controller->IsTargetVisible();
			break;
		case EEvacAIKnows::FallenTeammate:
			bKnows = IsValid(BotController) && IsValid(BotController->FindFallenTeammate());
			break;
		case EEvacAIKnows::LeaderInVehicle:
			bKnows = IsValid(BotController) && BotController->ShouldRideWithLeader();
			break;
		default:
			break;
		}
	}
	return bKnows != Data.bInvert;
}
