#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EvacAmmoPickup.generated.h"

class AEvacSurvivorCharacter;
class UEvacInteractableComponent;
class UStaticMeshComponent;

/**
 * A box of rounds, taken once with a press. Gives UEvacWeaponDefinition::RoundsPerBox, up to the limit, to every ammo type that
 * the survivor carries a firearm for.
 */
UCLASS()
class AEvacAmmoPickup : public AActor
{
	GENERATED_BODY()

public:
	AEvacAmmoPickup();

	virtual void BeginPlay() override;

	/** Whether the character carries a firearm and has room for spare rounds of some type. */
	static bool CanTake(const AEvacSurvivorCharacter* Character);

	/** Whether the spare rounds of every carried type are at the limit. False without a firearm. */
	static bool IsAmmoFull(const AEvacSurvivorCharacter* Character);

private:
	/** Server only. The box gives its rounds and disappears. */
	UFUNCTION()
	void OnInteractionCompleted(AEvacSurvivorCharacter* Character);

	UPROPERTY(VisibleAnywhere, Category = "Evac|Ammo")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Ammo")
	TObjectPtr<UEvacInteractableComponent> Interactable;
};
