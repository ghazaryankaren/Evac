#include "AI/EvacBTTask_Approach.h"

#include "AI/EvacAIAgent.h"
#include "AI/EvacAIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "Characters/EvacCharacter.h"
#include "EvacGameplayTags.h"

UEvacBTTask_Approach::UEvacBTTask_Approach()
{
	NodeName = TEXT("Approach");
	INIT_TASK_NODE_NOTIFY_FLAGS();
}

void UEvacBTTask_Approach::InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const EBTMemoryInit::Type InitType) const
{
	InitializeNodeMemory<FEvacSeatedRun>(NodeMemory, InitType);
}

uint16 UEvacBTTask_Approach::GetInstanceMemorySize() const
{
	return sizeof(FEvacSeatedRun);
}

EBTNodeResult::Type UEvacBTTask_Approach::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	return FEvacAIAgent(OwnerComp.GetAIOwner()).IsValid() ? EBTNodeResult::InProgress : EBTNodeResult::Failed;
}

void UEvacBTTask_Approach::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const float DeltaSeconds)
{
	// Acceptance radius, cm. Small, because the arrival test adds both capsules: a larger one would end the walk out of reach.
	constexpr float TargetAcceptance = 10.f;
	constexpr float LastKnownAcceptance = 50.f;
	constexpr float LastKnownReached = 100.f;

	const FEvacAIAgent Agent(OwnerComp.GetAIOwner());
	if (!Agent.IsValid())
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}
	AEvacCharacter* Target = Agent.Controller->GetTarget();
	if (!IsValid(Target))
	{
		// The tree is about to leave this branch.
		return;
	}
	Agent.Controller->FaceTarget();
	if (Agent.HasTag(UE::Evac::GameplayTags::State_Attacking))
	{
		Agent.Controller->StopMovement();
		return;
	}
	if (Target->IsInVehicle())
	{
		CastInstanceNodeMemory<FEvacSeatedRun>(NodeMemory)->Tick(Agent, Target, TargetAcceptance);
		return;
	}
	if (!Agent.Controller->IsTargetVisible())
	{
		// Go to where the enemy last saw the target, not to where it is now: nobody is tracked through walls. Once there, the
		// enemy waits until it forgets the target and the tree moves on to the search.
		const FVector LastKnown = Agent.Controller->GetLastKnownTargetLocation();
		const bool bFarFromPlace = FVector::Dist2D(LastKnown, Agent.Character->GetActorLocation()) > LastKnownReached;
		if (bFarFromPlace && (!Agent.IsWalking() || Agent.IsWalkingTo(Target)))
		{
			Agent.Controller->MoveToLocation(LastKnown, LastKnownAcceptance, /*bStopOnOverlap=*/false);
		}
		return;
	}
	if (!Agent.IsWalkingToward(Target))
	{
		Agent.WalkToward(Target, TargetAcceptance);
	}
}

void UEvacBTTask_Approach::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const EBTNodeResult::Type TaskResult)
{
	if (AAIController* Controller = OwnerComp.GetAIOwner())
	{
		Controller->StopMovement();
	}
	Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}
