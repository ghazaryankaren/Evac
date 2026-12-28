#pragma once

#include "CoreMinimal.h"
#include "Interaction/EvacInteractionDefinition.h"
#include "EvacDoorDefinition.generated.h"

class UCurveFloat;
class USoundBase;

/** Interaction settings and swing for one type of door. Every door of that type shares the asset. */
UCLASS(BlueprintType, Const)
class UEvacDoorDefinition final : public UEvacInteractionDefinition
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Door", meta = (ClampMin = "1", ClampMax = "180", Units = "deg"))
	float OpenAngle = 100.f;

	UPROPERTY(EditDefaultsOnly, Category = "Door", meta = (ClampMin = "0.01", Units = "s"))
	float OpenTime = 0.4f;

	/**
	 * Maps time, 0 to 1, to angle, 0 to 1. A value above 1 near the end makes the door hit its stop and bounce back. Empty: the
	 * swing slows down toward the end.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Door")
	TObjectPtr<UCurveFloat> OpenCurve;

	UPROPERTY(EditDefaultsOnly, Category = "Door|Sound")
	TObjectPtr<USoundBase> OpenSound;

	UPROPERTY(EditDefaultsOnly, Category = "Door|Sound", meta = (ClampMin = "0"))
	float OpenSoundVolume = 1.f;
};
