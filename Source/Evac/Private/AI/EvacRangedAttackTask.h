#pragma once

#include "CoreMinimal.h"
#include "AI/EvacAIAgent.h"
#include "StateTreeTaskBase.h"
#include "EvacRangedAttackTask.generated.h"

class AAIController;
class UStruct;

UENUM()
enum class EEvacGunnerMove : uint8
{
	Hold,
	/** Closes in on the target, or on where it was last seen. */
	Approach,
	BackOff,
	/** Walks to the spot found by the combat position query, or out of the player's way. */
	Reposition,
	/** Goes back to the player it follows. Bot only. */
	FollowLeader,
};

USTRUCT()
struct FEvacRangedAttackTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<AAIController> AIController = nullptr;

	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "0.05"))
	float BurstTime = 0.5f;

	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "0.0"))
	float BurstPause = 1.f;

	/** The shooter backs off when the target comes closer than this share of its preferred range. */
	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TooCloseShare = 0.5f;

	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "50.0"))
	float BackOffStep = 400.f;

	/** The shooter fires only while its body faces within this angle of the target, degrees. */
	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "0.0", ClampMax = "90.0"))
	float AimTolerance = 8.f;

	float BurstLeft = 0.f;
	float PauseLeft = 0.f;

	/** How long the target has been in sight without a break. The first shot waits for the reaction time. */
	float InSightTime = 0.f;

	float RepositionLeft = 0.f;

	/** The running combat position query, INDEX_NONE for none. */
	int32 PositionQueryId = INDEX_NONE;

	/** The result of the last query, until the shooter acts on it. */
	TOptional<FVector> FoundPosition;

	FEvacSeatedRun SeatedRun;

	/** The move chosen on the previous frame. */
	EEvacGunnerMove Move = EEvacGunnerMove::Hold;
};

/** Combat of a shooter, either an enemy or the bot. The bot also stays near its player and out of their way. */
USTRUCT(meta = (DisplayName = "Evac Ranged Attack", Category = "Evac|AI"))
struct FEvacRangedAttackTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FEvacRangedAttackTaskInstanceData;

	virtual const UStruct* GetInstanceDataType() const override
	{
		return FInstanceDataType::StaticStruct();
	}
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
