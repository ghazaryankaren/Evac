#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "MVVMViewModelBase.h"
#include "EvacMarkersViewModel.generated.h"

class AActor;
class AEvacExplosiveBarrel;
class AEvacSurvivorCharacter;
class UEvacInteractableComponent;
class USceneComponent;
enum class EEvacMatchPhase : uint8;

UENUM(BlueprintType)
enum class EEvacMarker : uint8
{
	/** The target of the current objective. After the hold, the helicopter. */
	Objective,
	/** A teammate who is down and waiting to be revived. */
	Teammate,
	/** The barrel to shoot at a roadblock. */
	Barrel,
	Count UMETA(Hidden)
};

/** A marker as it appears on screen. */
USTRUCT(BlueprintType)
struct FEvacMarkerOnScreen
{
	GENERATED_BODY()

	/** If false, ignore the rest. */
	UPROPERTY(BlueprintReadOnly, Category = "HUD|Markers")
	bool bVisible = false;

	/** Bottom center in viewport pixels, before the marker moves out of the way of the HUD blocks. */
	UPROPERTY(BlueprintReadOnly, Category = "HUD|Markers")
	FVector2D Position = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Markers")
	FText Name;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Markers")
	int32 Meters = 0;

	/** The target is behind the camera: the marker sits at the bottom edge with an arrow. */
	UPROPERTY(BlueprintReadOnly, Category = "HUD|Markers")
	bool bBehind = false;

	/** Key in UEvacMarkerWidget::IconTextures. None keeps the current icon. */
	UPROPERTY(BlueprintReadOnly, Category = "HUD|Markers")
	FName Icon;
};

/** What a marker is placed over. */
struct FEvacMarker
{
	/** Null while there is nothing to mark. */
	TWeakObjectPtr<const AActor> Target;

	/** The component of the target that the marker moves with. */
	TWeakObjectPtr<const USceneComponent> Anchor;

	/** Marker position in the space of Anchor. */
	FVector Offset = FVector::ZeroVector;

	FText Name;
	FName Icon;

	/** The marker is hidden from a player closer than this, cm. */
	float HideDistance = 0.f;
};

/**
 * Targets of the three HUD markers, for one player. Picks them on game events and looks for the nearest one a few times a second.
 * UEvacMarkerLayerWidget projects them onto the screen every frame, so nothing here is a notifying field.
 */
UCLASS(BlueprintType)
class UEvacMarkersViewModel final : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	/**
	 * Starts marking targets for this survivor. Calling it again with the same one does nothing, so any event may call it. Null
	 * removes the markers.
	 */
	void Follow(AEvacSurvivorCharacter* NewSurvivor);

	const FEvacMarker& Get(const EEvacMarker Marker) const
	{
		return Markers[static_cast<int32>(Marker)];
	}

	/**
	 * Returns false if there is nothing to mark or the target is too close to need a marker.
	 *
	 * @param OutPlace Marker position in world space.
	 * @param OutDistance Distance from the survivor to the target, cm.
	 */
	bool TryGetPlace(const EEvacMarker InMarker, FVector& OutPlace, double& OutDistance) const;

private:
	static constexpr int32 NumMarkers = static_cast<int32>(EEvacMarker::Count);

	void Unfollow();
	void StopTimers();

	void RefreshObjective();
	void RefreshTeammate();
	void RefreshBarrel();

	/** Returns the target of the current objective, or null if it has none. */
	const AActor* PickObjectiveThing(FText& OutName, FName& OutIcon);

	/** Returns the nearest visible actor with this tag, or null. */
	const AActor* FindNearestTagged(const FName Tag);
	const AActor* PickNearestCandidate() const;

	/** Whether this object's prompt is visible, or the survivor is walking to it after a press. */
	bool IsPromptAt(const AActor* Thing) const;

	/** Returns the survivor's distance on the ground plane to where the objective sends them, cm. */
	double GetObjectiveDistance(const FVector& From) const;

	FEvacMarker& Edit(const EEvacMarker Marker)
	{
		return Markers[static_cast<int32>(Marker)];
	}

	void OnMatchPhaseChanged(const EEvacMatchPhase NewPhase);
	void OnObjectiveChanged();
	void OnBarrelExploded();

	/** A survivor went down, was revived, or got a different survivor definition. */
	void OnSurvivorChanged();

	/** Listens to the survivors now in play. */
	void OnSurvivorsChanged();

	TWeakObjectPtr<AEvacSurvivorCharacter> Survivor;

	FEvacMarker Markers[NumMarkers];

	/** Actors tagged CandidatesTag. All objective actors are on the map from the start. */
	TArray<TWeakObjectPtr<const AActor>> Candidates;
	FName CandidatesTag;

	/** Collision bounds of the objective's target. */
	FBox ObjectiveBounds = FBox(ForceInit);

	/** The fuel cap of the objective's vehicle if only the cap counts, otherwise null. */
	TWeakObjectPtr<const UEvacInteractableComponent> ObjectiveCap;

	/** The barrel whose explosion the model listens for. */
	TWeakObjectPtr<AEvacExplosiveBarrel> MarkedBarrel;

	FTimerHandle ObjectiveTimerHandle;
	FTimerHandle BarrelTimerHandle;
};
