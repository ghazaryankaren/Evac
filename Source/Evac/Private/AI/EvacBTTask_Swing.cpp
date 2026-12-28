#include "AI/EvacBTTask_Swing.h"

#include "AI/EvacAIAgent.h"
#include "AI/EvacAIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "Characters/EvacCharacter.h"
#include "Combat/EvacCombatTypes.h"

namespace
{
	struct FSwingMemory
	{
		/** Time until the next press of the attack input. */
		float NextPress = 0.f;
	};
}

UEvacBTTask_Swing::UEvacBTTask_Swing()
{
	NodeName = TEXT("Swing");
	INIT_TASK_NODE_NOTIFY_FLAGS();
}

uint16 UEvacBTTask_Swing::GetInstanceMemorySize() const
{
	return sizeof(FSwingMemory);
}

FString UEvacBTTask_Swing::GetStaticDescription() const
{
	return FString::Printf(TEXT("%s: presses attack every %.2f s, within %.0f degrees"), *Super::GetStaticDescription(), PressInterval,
		FacingTolerance);
}

EBTNodeResult::Type UEvacBTTask_Swing::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	CastInstanceNodeMemory<FSwingMemory>(NodeMemory)->NextPress = 0.f;
	return FEvacAIAgent(OwnerComp.GetAIOwner()).IsValid() ? EBTNodeResult::InProgress : EBTNodeResult::Failed;
}

void UEvacBTTask_Swing::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const float DeltaSeconds)
{
	const FEvacAIAgent Agent(OwnerComp.GetAIOwner());
	if (!Agent.IsValid())
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}
	// A press lasts one frame, like a tap of the key.
	Agent.Controller->SetAbilityInput(EEvacAbilityInputID::Attack, /*bDown=*/false);
	AActor* Target = Agent.Controller->GetTarget();
	if (!IsValid(Target))
	{
		return;
	}
	Agent.Controller->FaceTarget();
	float& NextPress = CastInstanceNodeMemory<FSwingMemory>(NodeMemory)->NextPress;
	NextPress -= DeltaSeconds;
	if (NextPress <= 0.f && Agent.GetAngleTo(Target->GetActorLocation()) <= FacingTolerance)
	{
		// Presses continue during the swing: one lands in each combo window, and the combo ignores the rest.
		Agent.Controller->SetAbilityInput(EEvacAbilityInputID::Attack, /*bDown=*/true);
		NextPress = PressInterval;
	}
}

void UEvacBTTask_Swing::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const EBTNodeResult::Type TaskResult)
{
	if (AEvacAIController* Controller = Cast<AEvacAIController>(OwnerComp.GetAIOwner()))
	{
		Controller->SetAbilityInput(EEvacAbilityInputID::Attack, /*bDown=*/false);
	}
	Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}
