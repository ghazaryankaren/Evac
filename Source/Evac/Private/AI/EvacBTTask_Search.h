#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "EvacBTTask_Search.generated.h"

/** Runs FEvacSearchState as a Behavior Tree task. Succeeds once the enemy has found nobody and stood down. */
UCLASS(meta = (DisplayName = "Evac Search"))
class UEvacBTTask_Search final : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UEvacBTTask_Search();

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual uint16 GetInstanceMemorySize() const override;
	virtual FString GetStaticDescription() const override;

protected:
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const float DeltaSeconds) override;
	virtual void OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const EBTNodeResult::Type TaskResult) override;

private:
	/** How long the enemy looks around before it stands down. */
	UPROPERTY(EditAnywhere, Category = "Search", meta = (ClampMin = "0.0"))
	float LookAroundTime = 5.f;

	UPROPERTY(EditAnywhere, Category = "Search", meta = (ClampMin = "0.1"))
	float TurnInterval = 1.5f;
};
