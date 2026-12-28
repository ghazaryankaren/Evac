#pragma once

#include "CoreMinimal.h"
#include "StateTreeTaskBase.h"
#include "EvacRideTask.generated.h"

class AAIController;
class UStruct;

USTRUCT()
struct FEvacRideTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<AAIController> AIController = nullptr;

	/**
	 * The bot uses the door within this share of its range, so the server never finds the bot out of range. Must not be too
	 * small: the walkable ground ends short of the door, because the vehicle cuts itself out of the navmesh.
	 */
	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float RangeShare = 0.75f;

	/** Search extent for walkable ground around the door. */
	UPROPERTY(EditAnywhere, Category = Parameter)
	FVector DoorSearchExtent = FVector(200.f, 200.f, 300.f);

	/** The door of a rolling vehicle moves. Once it is this far from the goal of the walk, the bot repaths. */
	UPROPERTY(EditAnywhere, Category = Parameter, meta = (ClampMin = "10.0"))
	float RepathDistance = 60.f;

	/** Time left before the bot may retry a hold that did not start or an exit that the vehicle refused. */
	float RetryLeft = 0.f;

	/** Where the door was when the walk to it began. */
	FVector MoveGoal = FVector::ZeroVector;
};

/**
 * Gets the bot in through the passenger door with the same hold a player uses, and out when its player gets out. The bot never
 * drives.
 */
USTRUCT(meta = (DisplayName = "Evac Ride Along", Category = "Evac|AI"))
struct FEvacRideTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FEvacRideTaskInstanceData;

	virtual const UStruct* GetInstanceDataType() const override
	{
		return FInstanceDataType::StaticStruct();
	}
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
