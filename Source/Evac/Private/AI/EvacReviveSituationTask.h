#pragma once

#include "CoreMinimal.h"
#include "AI/EvacReviveRules.h"
#include "StateTreeTaskBase.h"
#include "EvacReviveSituationTask.generated.h"

class AAIController;
class UStruct;

USTRUCT()
struct FEvacReviveSituationTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<AAIController> AIController = nullptr;

	/** The last choice. Fight while nobody is down. */
	EEvacReviveChoice Choice = EEvacReviveChoice::Fight;

	double NextCheck = -1.0;

	/** Negative while the bot is not holding back from a revive. */
	double HoldingBackSince = -1.0;

	/** Negative while the bot is not reviving anyone. */
	double LiftingSince = -1.0;

	/** When a threat to the revive was last seen. */
	double LastThreatTime = -1000.0;

	/** Called when nobody is down, so that the next fall is judged from scratch. */
	void ForgetFallen()
	{
		Choice = EEvacReviveChoice::Fight;
		HoldingBackSince = -1.0;
		LiftingSince = -1.0;
		LastThreatTime = -1000.0;
	}
};

/**
 * Decides several times a second whether the bot revives a fallen teammate or fights first, see FEvacReviveRules. A global task,
 * because its choice moves the tree from state to state.
 */
USTRUCT(meta = (DisplayName = "Evac Choose Lift Or Fight", Category = "Evac|AI"))
struct FEvacReviveSituationTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FEvacReviveSituationTaskInstanceData;

	virtual const UStruct* GetInstanceDataType() const override
	{
		return FInstanceDataType::StaticStruct();
	}
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
