#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EvacObjectiveList.generated.h"

class UEvacObjectiveSet;

/**
 * Placed once on a map, it hands the map's objectives to the game state when the match starts. Maps without one, such as the test
 * maps, show no objectives.
 */
UCLASS()
class AEvacObjectiveList final : public AActor
{
	GENERATED_BODY()

public:
	AEvacObjectiveList();

	virtual void BeginPlay() override;

private:
	UPROPERTY(EditAnywhere, Category = "Evac|Objectives")
	TObjectPtr<const UEvacObjectiveSet> Objectives;
};
