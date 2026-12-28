#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EvacWaveSet.generated.h"

class UEvacEnemyDefinition;

USTRUCT(BlueprintType)
struct FEvacWaveGroup
{
	GENERATED_BODY()

	/** Type of the enemies. If empty, the group spawns nobody. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	TObjectPtr<const UEvacEnemyDefinition> Enemy;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave", meta = (ClampMin = "1"))
	int32 Count = 1;
};

USTRUCT(BlueprintType)
struct FEvacWave
{
	GENERATED_BODY()

	/** Time from the radio call to the wave. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave", meta = (ClampMin = "0", Units = "s"))
	float StartTime = 0.f;

	/** The spawn points of this direction share the wave's enemies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	FName Direction;

	/** How long before the wave the HUD announces its direction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave", meta = (ClampMin = "0", Units = "s"))
	float WarningTime = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	TArray<FEvacWaveGroup> Groups;
};

/** Wave rules, kept apart from the world so that tests can check them. */
struct FEvacWaveRules
{
	/** A place where an enemy of a wave could appear. */
	struct FSpot
	{
		FVector Location = FVector::ZeroVector;

		/** Whether a player would see the enemy appear. */
		bool bSeen = false;

		/** The distance to the nearest player, cm. */
		float PlayerDistance = 0.f;

		/** The distance from the spawn point the designer placed, cm. */
		float PointDistance = 0.f;
	};

	/** Returns how many enemies a wave has. Groups without a type do not count. */
	static int32 CountEnemies(const FEvacWave& Wave);

	/** Splits Count enemies between Points spawn points as evenly as possible; the first points get the extra ones. */
	static TArray<int32> SplitAcrossPoints(const int32 Count, const int32 Points);

	/**
	 * Sorts the spots in the order they should be tried. First come spots that no player sees and that are at least
	 * InMinPlayerDistance away from the players, nearest to the spawn point first. Then unseen spots closer to the players,
	 * farthest from them first. Visible spots come last, again farthest first.
	 */
	static void SortSpots(TArray<FSpot>& OutSpots, const float InMinPlayerDistance);
};

/**
 * Schedule of a hold: which waves come between the radio call and the helicopter. Designers edit it as data, and the hold point
 * on the map runs it with the map's spawn points.
 */
UCLASS(BlueprintType, Const)
class UEvacWaveSet final : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	/** Reports a set without waves, an empty wave, a group without a type, and a wave without a direction or after the hold. */
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Time from the radio call to the helicopter. No wave starts after it. */
	UPROPERTY(EditDefaultsOnly, Category = "Waves", meta = (ClampMin = "1", Units = "s"))
	float HoldDuration = 90.f;

	/** The waves in any order: each has its own start time. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Waves")
	TArray<FEvacWave> Waves;
};
