#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EvacWalkZone.generated.h"

class UBoxComponent;

/**
 * A narrow place where survivors walk instead of running. The sprint button gives the normal run there, and sprinting is not
 * possible. A level designer places and sizes the box.
 *
 * The box has no collision. The movement component checks by location, so the owner's machine, the server and a replayed move get
 * the same answer, and nothing here can stop a bullet or a query.
 */
UCLASS()
class AEvacWalkZone final : public AActor
{
	GENERATED_BODY()

public:
	AEvacWalkZone();

	/** Whether the point is inside the box. World space. */
	bool Contains(const FVector& Point) const;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Evac")
	TObjectPtr<UBoxComponent> Area;
};
