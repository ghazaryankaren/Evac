#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

/** Darkens the left and the bottom of the picture so the text stays readable. */
class SEvacShade final : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SEvacShade)
	{
	}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
	}
	virtual FVector2D ComputeDesiredSize(float) const override
	{
		return FVector2D::ZeroVector;
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out,
		const int32 Layer, const FWidgetStyle& Style, const bool bParentEnabled) const override;
};
