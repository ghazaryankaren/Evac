#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "EvacHeldGrenadeComponent.generated.h"

class AEvacSurvivorCharacter;
class UAnimMontage;
class UEvacGrenadeDefinition;

/**
 * The grenade in the throwing hand, on the bone where the thrown grenade starts. Visible from the start of a throw until the
 * release. The montage of the throw plays on every machine, so each of them shows and hides the grenade on its own.
 */
UCLASS(ClassGroup = (Evac))
class UEvacHeldGrenadeComponent final : public UStaticMeshComponent
{
	GENERATED_BODY()

public:
	UEvacHeldGrenadeComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Never null: only a survivor has this component. */
	AEvacSurvivorCharacter* GetOwningSurvivor() const;

	/** Returns the survivor's kind of grenade, null for none. */
	const UEvacGrenadeDefinition* GetGrenade() const;

	/** The body has a new animation instance: listens to its montages again. */
	UFUNCTION()
	void OnBodyAnimInitialized();

	UFUNCTION()
	void OnMontageStarted(UAnimMontage* Montage);

	/** Hides the grenade if the throw was interrupted before the release. */
	UFUNCTION()
	void OnMontageEnded(UAnimMontage* Montage, bool bInterrupted);

	void Hide();

	/** Hides the grenade at the moment of release. */
	FTimerHandle ReleaseTimerHandle;
};
