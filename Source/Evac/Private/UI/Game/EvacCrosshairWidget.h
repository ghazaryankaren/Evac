#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EvacCrosshairWidget.generated.h"

class UEvacGearViewModel;
class UWidget;

/**
 * The crosshair. Its strokes spread with the cone of the next shot. A widget ticks right before its children are laid out, so the
 * strokes are painted where this tick put them. When there is nothing to aim, the widget is collapsed and does not tick.
 */
UCLASS()
class UEvacCrosshairWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** A null model keeps the last look. */
	void SetViewModel(UEvacGearViewModel* InViewModel);

protected:
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;

private:
	void Unbind();
	void Refresh();

	/** Moves the strokes only when the width has changed. */
	void RefreshStrokes();

	/** Returns the width in layout units, or the current one if there is nothing to measure. */
	float GetWantedSize() const;

	/** Returns the radius on this player's screen of a cone from the camera, in layout units. HalfAngle is in degrees. */
	float GetConeRadius(const float HalfAngle) const;

	/** In the widget blueprint every stroke is at the center. This class moves them out. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> CrosshairTop;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> CrosshairBottom;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> CrosshairLeft;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> CrosshairRight;

	UPROPERTY(Transient)
	TObjectPtr<UEvacGearViewModel> ViewModel;

	/** Negative until the strokes are first moved. */
	float ShownSize = -1.f;
};
