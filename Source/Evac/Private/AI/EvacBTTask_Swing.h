#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "EvacBTTask_Swing.generated.h"

/**
 * Presses the attack input like a player would, so the combo's own rules decide what each press does. Never finishes on its own:
 * the tree's decorators abort it.
 */
UCLASS(meta = (DisplayName = "Evac Swing"))
class UEvacBTTask_Swing final : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UEvacBTTask_Swing();

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual uint16 GetInstanceMemorySize() const override;
	virtual FString GetStaticDescription() const override;

protected:
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const float DeltaSeconds) override;
	virtual void OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, const EBTNodeResult::Type TaskResult) override;

private:
	/** Short enough for a press to land in each combo window. */
	UPROPERTY(EditAnywhere, Category = "Swing", meta = (ClampMin = "0.05"))
	float PressInterval = 0.35f;

	/** The enemy swings only while the target is within this angle of its facing direction, degrees. */
	UPROPERTY(EditAnywhere, Category = "Swing", meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float FacingTolerance = 35.f;
};
