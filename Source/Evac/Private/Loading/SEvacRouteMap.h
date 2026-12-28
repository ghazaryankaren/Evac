#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Math/Interval.h"
#include "Rendering/SlateLayoutTransform.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

struct FEvacLoadingProgress;
struct FEvacRouteBrushwork;
struct FSlateBrush;

/**
 * Paints either the screen's picture or the route over it. They are two widgets of one class because the shade lies between them.
 * Covers a screen of any shape: what does not fit is cut off.
 * Only one of them may advance the progress, or it would run twice as fast.
 */
class SEvacRouteMap final : public SLeafWidget
{
public:
	// clang-format off
	SLATE_BEGIN_ARGS(SEvacRouteMap) : _Plate(nullptr), _bCentered(false), _bRoute(false)
	{
	}

		/** The picture. Null for the route. */
		SLATE_ARGUMENT(const FSlateBrush*, Plate)
		/** Whether a wide screen shows the middle of the picture instead of the part with the places. */
		SLATE_ARGUMENT(bool, bCentered)
		SLATE_ARGUMENT(bool, bRoute)
		/** Font of the place names. */
		SLATE_ARGUMENT(FSlateFontInfo, Font)
		SLATE_ARGUMENT(TArray<FText>, Names)
		/** The progress, for the widget that advances it. */
		SLATE_ARGUMENT(TSharedPtr<FEvacLoadingProgress>, Progress)
		/** The progress, for the widget that only displays it. */
		SLATE_ARGUMENT(TSharedPtr<FEvacLoadingProgress>, Shown)
	SLATE_END_ARGS()
	// clang-format on

	void Construct(const FArguments& InArgs);

	/** Returns the loading progress at which the route reaches each place, in order. */
	static TArray<float> GetPlaceShares();

	/** Returns the heights of the highest and the lowest place on the picture, in layout units. */
	static FFloatInterval GetPlaceHeights();

	/**
	 * Returns the transform from layout units to a screen of this size.
	 *
	 * @param bCentered Whether to cut the picture evenly. Otherwise the places stay above the progress line, unless the screen
	 *	is wider than about 2.5:1: then there is not enough height for all of them.
	 */
	static FSlateLayoutTransform GetCover(const FVector2f& Screen, const bool bCentered);

	virtual FVector2D ComputeDesiredSize(float) const override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Screen, const FSlateRect& Culling, FSlateWindowElementList& Out,
		const int32 Layer, const FWidgetStyle& Style, const bool bParentEnabled) const override;

private:
	/**
	 * Paints the places with their names: gray ahead, orange with a ring once the route has reached them. Takes four layers.
	 *
	 * @param Layer The lowest layer.
	 * @param Traveled How far the route is drawn, in road points.
	 * @param Time Time since the screen appeared, s.
	 */
	void PaintPlaces(const FEvacRouteBrushwork& Brushwork, const int32 Layer, const float Traveled, const float Time) const;

	/**
	 * Paints the name of a place on its plate. Takes two layers.
	 *
	 * @param Layer The lower layer.
	 * @param Sign Center of the place's sign.
	 * @param bLeft Whether the plate is to the left of the sign instead of the right.
	 * @param Accent Color of the stripe on the plate's edge nearest the sign.
	 */
	void PaintPlaceName(const FEvacRouteBrushwork& Brushwork, const int32 Layer, const FText& Name,
		const FVector2f& Sign, const bool bLeft, const FLinearColor& Accent) const;

	const FSlateBrush* Plate = nullptr;
	bool bCentered = false;
	bool bRoute = false;
	FSlateFontInfo Font;
	TArray<FText> Names;

	/** The progress to advance and the progress only to display. Only one of them is set. */
	TSharedPtr<FEvacLoadingProgress> Progress;
	TSharedPtr<FEvacLoadingProgress> Shown;

	/** Creation time, in platform seconds. */
	double Born = 0.0;
};
