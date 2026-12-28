#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Game/EvacMarkersViewModel.h"
#include "EvacMarkerLayerWidget.generated.h"

class UEvacMarkerWidget;
class UWidget;

/**
 * Keeps the HUD's markers on their targets. One widget does it for all of them, because a hidden marker is collapsed and does not
 * tick. It ticks right before its children are laid out, so the markers match this frame's camera.
 */
UCLASS()
class UEvacMarkerLayerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Sets what the markers point at. Null hides them. */
	void SetViewModel(UEvacMarkersViewModel* InViewModel);

	/** Sets the HUD parts that no marker may cover. Null ones are skipped. */
	void SetBlocks(const TArray<UWidget*>& InBlocks);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;

private:
	struct FMarkerState
	{
		TWeakObjectPtr<UEvacMarkerWidget> Widget;
		FEvacMarkerOnScreen Shown;

		/** The widget's position, in layout units. */
		FVector2D Place = FVector2D::ZeroVector;

		/** Time since the marker appeared, s. Negative while it is hidden. */
		float Time = -1.f;
	};

	void UpdateMarker(const EEvacMarker Marker, const FGeometry& MyGeometry, const float DeltaTime);

	/** Returns the marker as this frame's camera sees it, or an invisible one if there is nothing to show. */
	FEvacMarkerOnScreen Project(const EEvacMarker Marker) const;

	/**
	 * Finds a marker's position in viewport pixels, kept inside the screen edges. For a target behind the camera it is at the
	 * bottom edge. The barrel's marker is never moved to an edge: if the barrel is off screen, this returns false.
	 */
	bool TryGetScreenPosition(const EEvacMarker InMarker, const FVector& InPlace, FVector2D& OutPosition, bool& bOutBehind) const;

	/** Returns Place, in layout units, moved so that the marker covers no HUD block. */
	FVector2D GetClearPlace(const UEvacMarkerWidget* Widget, const FVector2D& Place, const FGeometry& MyGeometry) const;

	/** Each marker is on a canvas panel, aligned by its bottom center. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacMarkerWidget> ShootMarkerWidget;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacMarkerWidget> ObjectiveMarkerWidget;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacMarkerWidget> TeammateMarkerWidget;

	UPROPERTY(Transient)
	TObjectPtr<UEvacMarkersViewModel> ViewModel;

	FMarkerState States[static_cast<int32>(EEvacMarker::Count)];
	TArray<TWeakObjectPtr<UWidget>> Blocks;
};
