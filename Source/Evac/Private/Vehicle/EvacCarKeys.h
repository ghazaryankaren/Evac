#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EvacCarKeys.generated.h"

class AEvacPushable;
class AEvacSurvivorCharacter;
class AEvacVehicle;
class UEvacInteractableComponent;
class UStaticMeshComponent;

/**
 * A vehicle with keys on the level starts locked. Whoever picks the keys up gets in first, and from then on the vehicle is open
 * to both players.
 */
UCLASS()
class AEvacCarKeys final : public AActor
{
	GENERATED_BODY()

public:
	AEvacCarKeys();

	virtual void BeginPlay() override;

	UFUNCTION(BlueprintPure, Category = "Evac|Keys")
	bool IsCovered() const;

private:
	UFUNCTION()
	void OnTaken(AEvacSurvivorCharacter* Character);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Keys", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Keys", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UEvacInteractableComponent> Interactable;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Evac|Keys", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<AEvacVehicle> Vehicle;

	/** Stands over the keys at the start and covers them until it is pushed away. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Evac|Keys", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<AEvacPushable> Cover;
};
