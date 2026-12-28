#pragma once

#include "CoreMinimal.h"
#include "StateTreeConditionBase.h"
#include "EvacAIKnowsCondition.generated.h"

class AAIController;
class UStruct;

/** What an AI-driven character may know. */
UENUM()
enum class EEvacAIKnows : uint8
{
	/** It has a target that it saw, heard, was hurt by or was told about, and has not forgotten. */
	Target,
	/** It was alerted and has not stood down yet. */
	Alarm,
	TargetInSight,
	/** The bot should go and revive a fallen teammate now. */
	FallenTeammate,
	/** The player that the bot follows is in a vehicle and no enemy blocks the way to it, or the bot itself is still in one. */
	LeaderInVehicle,
};

USTRUCT()
struct FEvacAIKnowsConditionInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = Context)
	TObjectPtr<AAIController> AIController = nullptr;

	UPROPERTY(EditAnywhere, Category = Parameter)
	EEvacAIKnows Knows = EEvacAIKnows::Target;

	UPROPERTY(EditAnywhere, Category = Parameter)
	bool bInvert = false;
};

/** The knowledge lives in the controller, so one StateTree works for every character of a kind. */
USTRUCT(meta = (DisplayName = "Evac AI Knows", Category = "Evac|AI"))
struct FEvacAIKnowsCondition : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FEvacAIKnowsConditionInstanceData;

	virtual const UStruct* GetInstanceDataType() const override
	{
		return FInstanceDataType::StaticStruct();
	}
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};
