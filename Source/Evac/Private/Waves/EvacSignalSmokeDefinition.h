#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EvacSignalSmokeDefinition.generated.h"

class UEvacGrenadeDefinition;
class UNiagaraSystem;
class USoundBase;
class UStaticMesh;

/** Data of the smoke can that marks the pad for the helicopter: how it is thrown, looks and sounds. */
UCLASS(BlueprintType, Const)
class UEvacSignalSmokeDefinition final : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Signal smoke")
	TObjectPtr<UStaticMesh> Mesh;

	/** The survivor's throw: its montages, the hand and the release time. */
	UPROPERTY(EditDefaultsOnly, Category = "Signal smoke|Throw")
	TObjectPtr<const UEvacGrenadeDefinition> Throw;

	/** Delay between the radio call and the throw, so that the hand puts the radio down first. */
	UPROPERTY(EditDefaultsOnly, Category = "Signal smoke|Throw", meta = (ClampMin = "0", Units = "s"))
	float ThrowDelay = 0.35f;

	/** Flight time of the can to the pad. The speed and the arc follow from it. */
	UPROPERTY(EditDefaultsOnly, Category = "Signal smoke|Throw", meta = (ClampMin = "0.2", Units = "s"))
	float FlightSeconds = 0.95f;

	/** Time from the release to the first smoke, long enough for the can to land. */
	UPROPERTY(EditDefaultsOnly, Category = "Signal smoke", meta = (ClampMin = "0", Units = "s"))
	float FuseSeconds = 1.5f;

	/** Must have the float parameters Spawn, Wash and Opacity (FEvacSignalSmokePhase). */
	UPROPERTY(EditDefaultsOnly, Category = "Signal smoke")
	TObjectPtr<UNiagaraSystem> Smoke;

	/** Plays once when the smoke starts. */
	UPROPERTY(EditDefaultsOnly, Category = "Signal smoke")
	TObjectPtr<USoundBase> LightSound;

	/** Plays while the can is smoking. Must be a loop. */
	UPROPERTY(EditDefaultsOnly, Category = "Signal smoke")
	TObjectPtr<USoundBase> HissSound;

	/** The can hitting the ground. A random one plays. */
	UPROPERTY(EditDefaultsOnly, Category = "Signal smoke|Throw")
	TArray<TObjectPtr<USoundBase>> BounceSounds;
};
