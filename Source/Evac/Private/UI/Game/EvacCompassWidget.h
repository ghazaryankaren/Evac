#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "EvacCompassWidget.generated.h"

/**
 * The HUD compass: shows where the player's camera is facing. North is world +X, as in the wave warnings. It paints itself
 * instead of using child widgets, because the scale moves every frame and has some forty strokes.
 */
UCLASS()
class UEvacCompassWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Returns the label for this degree: the letters of a compass point every 45 degrees, a number elsewhere. */
	static FText GetBearingText(const int32 Degrees);

	/** Returns the degree shown under the pointer: the nearest compass point if it is within Snap degrees, otherwise the whole degree. */
	static int32 GetShownBearing(const float Degrees, const float Snap);

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
		const bool bParentEnabled) const override;

private:
	void SetHeading(const float Degrees);

	/** Updates BearingText if the bearing under the pointer has changed. */
	void UpdateBearing();

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FSlateFontInfo LabelFont;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FSlateFontInfo BearingFont;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor LineColor = FLinearColor(0.88f, 0.87f, 0.82f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor BearingColor = FLinearColor(1.f, 0.18f, 0.05f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FSlateBrush Pointer;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look", meta = (ClampMin = "0.5"))
	float UnitsPerDegree = 2.66f;

	/** Opacity of the strip behind the scale, at its center. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look", meta = (ClampMin = "0", ClampMax = "1"))
	float BackOpacity = 0.5f;

	/** The pointer snaps to a compass point within this many degrees. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look", meta = (ClampMin = "0", ClampMax = "20"))
	float PointSnap = 6.f;

	/** Degrees clockwise from north, 0 to 360. */
	float Heading = 0.f;

	/** All labels of the scale, clockwise from north. Kept, because a lookup in the string table is too slow for every paint. */
	TArray<FText> ScaleLabels;

	/** The label under the pointer and its degree. */
	FText BearingText;
	int32 ShownBearing = INDEX_NONE;
};
