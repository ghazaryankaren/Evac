#include "AI/EvacBTService_TargetInReach.h"

#include "AI/EvacAIAgent.h"
#include "AI/EvacAIController.h"
#include "AI/EvacAIDefinition.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Characters/EvacCharacter.h"
#include "Combat/EvacShotTrace.h"

namespace
{
	/**
	 * Whether the agent's attack reaches the target: close enough on the ground plane and not behind a wall or a closed door.
	 * False without a target.
	 */
	bool IsInReach(const FEvacAIAgent& Agent, const AEvacCharacter* Target)
	{
		// Extra reach for a seated target, cm: the attack hits the side of the vehicle, which is closer than the seat.
		constexpr float SeatedReachBonus = 60.f;
		if (!IsValid(Target))
		{
			return false;
		}
		const float Reach = Agent.Definition->AttackRange + (Target->IsInVehicle() ? SeatedReachBonus : 0.f);
		return FVector::Dist2D(Agent.Character->GetActorLocation(), Target->GetActorLocation()) <= Reach
			&& !FEvacShotTrace::IsCoveredFromBlow(Agent.Character, Target);
	}
}

UEvacBTService_TargetInReach::UEvacBTService_TargetInReach()
{
	NodeName = TEXT("Target in reach");
	INIT_SERVICE_NODE_NOTIFY_FLAGS();
	// The key selects the branch below, so it has to be up to date before the search and during the fight.
	bCallTickOnSearchStart = true;
	Interval = 0.05f;
	RandomDeviation = 0.f;
	BlackboardKey.AddBoolFilter(this, GET_MEMBER_NAME_CHECKED(UEvacBTService_TargetInReach, BlackboardKey));
}

void UEvacBTService_TargetInReach::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);
	const FEvacAIAgent Agent(OwnerComp.GetAIOwner());
	if (UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent())
	{
		const AEvacCharacter* Target = Agent.IsValid() ? Agent.Controller->GetTarget() : nullptr;
		Blackboard->SetValueAsBool(BlackboardKey.SelectedKeyName, IsInReach(Agent, Target));
	}
}
