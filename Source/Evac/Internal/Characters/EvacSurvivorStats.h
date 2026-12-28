#pragma once

#include "CoreMinimal.h"
#include "EvacSurvivorStats.generated.h"

/** A survivor's match stats for the results screen. Counted on the server and replicated to every machine. */
USTRUCT(BlueprintType)
struct FEvacSurvivorStats
{
	GENERATED_BODY()

	/** Returns the share of shots that hit, 0 to 1. */
	float GetAccuracy() const
	{
		return ShotsFired > 0 ? static_cast<float>(ShotsHit) / ShotsFired : 0.f;
	}

	UPROPERTY(BlueprintReadOnly, Category = "Evac|Stats")
	int32 Kills = 0;

	/** Teammates revived. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Stats")
	int32 Lifts = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evac|Stats")
	int32 Falls = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Evac|Stats")
	int32 ShotsFired = 0;

	/** Shots that hit an enemy. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Stats")
	int32 ShotsHit = 0;
};
