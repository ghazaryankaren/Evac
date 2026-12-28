#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Services/BTService_BlackboardBase.h"
#include "EvacBTService_TargetInReach.generated.h"

/**
 * Writes to a bool key whether the target is within the enemy's attack range. The decorators of the fight branch use it to choose
 * between swinging and approaching.
 */
UCLASS(meta = (DisplayName = "Evac Target In Reach"))
class UEvacBTService_TargetInReach final : public UBTService_BlackboardBase
{
	GENERATED_BODY()

public:
	UEvacBTService_TargetInReach();

protected:
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const float DeltaSeconds) override;
};
