#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "EvacCheckpoint.generated.h"

class AEvacVehicle;
class UArrowComponent;
class UBoxComponent;
class UPrimitiveComponent;

/**
 * A place on the map where the survivors come back when all of them are down. A survivor reaches it by walking into its box, and
 * the two arrows mark where the two survivors stand when they come back. An earlier checkpoint never replaces a later one. It
 * does its work only on the server.
 */
UCLASS()
class AEvacCheckpoint final : public AActor
{
	GENERATED_BODY()

public:
	AEvacCheckpoint();

	int32 GetOrder() const
	{
		return Order;
	}

	/** Returns the vehicle next to which the survivors come back, null when they come back at the arrows. */
	AEvacVehicle* GetReturnVehicle() const
	{
		return ReturnBesideVehicle;
	}

	/** Returns where the survivors stand when they come back, one transform for each. */
	TArray<FTransform> GetSpawnTransforms() const;

protected:
	virtual void BeginPlay() override;

private:
	/** A survivor who walks into the box on their feet reaches the checkpoint. */
	UFUNCTION()
	void OnOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UPROPERTY(VisibleAnywhere, Category = "Evac|Checkpoint")
	TObjectPtr<UBoxComponent> Area;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Checkpoint")
	TObjectPtr<UArrowComponent> FirstSpot;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Checkpoint")
	TObjectPtr<UArrowComponent> SecondSpot;

	/** Later checkpoints have higher numbers. */
	UPROPERTY(EditAnywhere, Category = "Evac|Checkpoint")
	int32 Order = 0;

	/**
	 * If set, the survivors come back at the doors of this vehicle, wherever it is by then, and at the arrows only when there is
	 * no room next to it. For a checkpoint whose vehicle drives on.
	 */
	UPROPERTY(EditAnywhere, Category = "Evac|Checkpoint")
	TObjectPtr<AEvacVehicle> ReturnBesideVehicle;

	/** Sent to the objectives when a survivor reaches the checkpoint. Empty: nothing is sent. */
	UPROPERTY(EditAnywhere, Category = "Evac|Checkpoint", meta = (Categories = "Objective"))
	FGameplayTag ReachedEvent;
};
