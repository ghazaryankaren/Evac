#pragma once

#include "CoreMinimal.h"
#include "UI/Game/EvacHitMarks.h"
#include "UI/Game/EvacMarkersViewModel.h"
#include "EvacHUDStandIn.generated.h"

class UEvacGearViewModel;
class UEvacInteractionViewModel;
class UEvacObjectiveViewModel;
class UEvacVitalsViewModel;

/** Fixed values for what the HUD widgets normally read from the game every frame. */
struct FEvacHUDStill
{
	/** Compass heading, degrees clockwise from north. */
	float Heading = 0.f;

	TArray<FEvacHitArc> HitArcs;

	/** One per EEvacMarker, in the same order. */
	FEvacMarkerOnScreen Markers[static_cast<int32>(EEvacMarker::Count)];

	/** 0 right after a throw, 1 when ready. */
	float GrenadeShare = 1.f;

	float SpeedKmh = 0.f;

	/** 0 to 1. */
	float FuelShare = 0.f;

	/** In layout units. */
	float CrosshairSize = 0.f;
};

/**
 * Made-up values for the whole HUD: view models that follow nobody, and what the widgets would otherwise read from the game. The
 * code that creates it fills it in, and AEvacHUD::SetStandIn shows it.
 */
UCLASS(MinimalAPI)
class UEvacHUDStandIn final : public UObject
{
	GENERATED_BODY()

public:
	UEvacHUDStandIn();

	UEvacVitalsViewModel* GetOwnVitals() const
	{
		return OwnVitals;
	}

	UEvacVitalsViewModel* GetTeammateVitals() const
	{
		return TeammateVitals;
	}

	UEvacGearViewModel* GetGear() const
	{
		return Gear;
	}

	UEvacObjectiveViewModel* GetObjective() const
	{
		return Objective;
	}

	UEvacInteractionViewModel* GetPrompt() const
	{
		return Prompt;
	}

	void SetStill(const FEvacHUDStill& InStill)
	{
		Still = InStill;
	}
	const FEvacHUDStill& GetStill() const
	{
		return Still;
	}

private:
	UPROPERTY(Transient)
	TObjectPtr<UEvacVitalsViewModel> OwnVitals;

	UPROPERTY(Transient)
	TObjectPtr<UEvacVitalsViewModel> TeammateVitals;

	UPROPERTY(Transient)
	TObjectPtr<UEvacGearViewModel> Gear;

	UPROPERTY(Transient)
	TObjectPtr<UEvacObjectiveViewModel> Objective;

	UPROPERTY(Transient)
	TObjectPtr<UEvacInteractionViewModel> Prompt;

	FEvacHUDStill Still;
};
