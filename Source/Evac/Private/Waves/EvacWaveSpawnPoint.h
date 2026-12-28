#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EvacWaveSpawnPoint.generated.h"

class UArrowComponent;
class USceneComponent;
class UTextRenderComponent;

/**
 * A place that waves come from. A designer places it on the map and sets its direction; points with the same direction share the
 * enemies of its waves. In the editor the point shows an arrow and a label with the direction and the enemies that the map's wave
 * sets send through it. Neither is shown in the game.
 */
UCLASS()
class AEvacWaveSpawnPoint final : public AActor
{
	GENERATED_BODY()

public:
	AEvacWaveSpawnPoint();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	FName GetDirection() const
	{
		return Direction;
	}

	/** Returns the direction as shown in the HUD: DirectionText, or the direction's own name if that is empty. */
	FText GetDirectionText() const;

	/** Returns the spawn transform of an enemy by index: the first one at the point, the others around it on the navmesh. */
	FTransform GetSpawnTransform(const int32 Index) const;

	/**
	 * Server only. Finds places for Count enemies near the point. Each has a path to Goal, and better ones come first, see
	 * FEvacWaveRules::SortSpots. Always returns Count places: if too few are found, the remaining enemies are placed at the point
	 * itself.
	 */
	TArray<FTransform> FindSpawnTransforms(const int32 Count, const FVector& Goal) const;

#if WITH_EDITOR
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Reports a point off the navmesh, because its enemies could not walk away from it. */
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;

	/** Updates the label: the direction and how many enemies the map's wave sets send this way. */
	void RefreshPreview();
#endif

private:
	/** Returns up to Count places within HideRadius that have a path to Goal. Empty if the point itself has no path there. */
	TArray<FTransform> FindPlacesWithWay(const int32 Count, const FVector& Goal) const;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Waves")
	TObjectPtr<USceneComponent> Root;

	/** The direction as named in the wave sets. */
	UPROPERTY(EditAnywhere, Category = "Evac|Waves")
	FName Direction = TEXT("North");

	/** The direction as shown in the HUD. */
	UPROPERTY(EditAnywhere, Category = "Evac|Waves")
	FText DirectionText;

	/** Distance from the point to the second enemy. Each next one is a little farther out. */
	UPROPERTY(EditAnywhere, Category = "Evac|Waves", meta = (ClampMin = "0", Units = "cm"))
	float SpreadRadius = 150.f;

	/** How far from the point to look for a place the players do not see. 0 means always at the point itself. */
	UPROPERTY(EditAnywhere, Category = "Evac|Waves", meta = (ClampMin = "0", Units = "cm"))
	float HideRadius = 1500.f;

	/** An enemy spawns closer to a player than this only if there is no other place. */
	UPROPERTY(EditAnywhere, Category = "Evac|Waves", meta = (ClampMin = "0", Units = "cm"))
	float MinPlayerDistance = 1500.f;

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UArrowComponent> Arrow;

	UPROPERTY()
	TObjectPtr<UTextRenderComponent> Label;
#endif
};
