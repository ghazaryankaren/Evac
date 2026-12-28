#include "Loading/SEvacShade.h"

#include "Loading/EvacLoadingStyle.h"
#include "Rendering/DrawElements.h"

int32 SEvacShade::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out,
	const int32 Layer, const FWidgetStyle& Style, const bool bParentEnabled) const
{
	// Gradient stops: the position as a fraction of the width or height, and the opacity there.
	const FVector2f SideStops[] = { { 0.f, 0.97f }, { 0.25f, 0.92f }, { 0.42f, 0.6f }, { 0.6f, 0.36f }, { 1.f, 0.27f } };
	const FVector2f LowStops[] = { { 0.f, 0.f }, { 0.59f, 0.f }, { 0.88f, 0.74f }, { 1.f, 1.f } };
	const FVector2f Size(Geometry.GetLocalSize());
	const FLinearColor Tint = Style.GetColorAndOpacityTint();
	const auto MakeDark = [&Tint](float Opacity)
	{
		return FEvacLoadingStyle::Ink.CopyWithNewOpacity(Opacity) * Tint;
	};
	TArray<FSlateGradientStop> Side;
	for (const FVector2f& Stop : SideStops)
	{
		Side.Emplace(FVector2f(Stop.X * Size.X, 0.f), MakeDark(Stop.Y));
	}
	// Orient_Vertical means vertical stripes in Slate, so this gradient runs from left to right.
	FSlateDrawElement::MakeGradient(Out, Layer, Geometry.ToPaintGeometry(), Side, Orient_Vertical, ESlateDrawEffect::None);
	TArray<FSlateGradientStop> Low;
	for (const FVector2f& Stop : LowStops)
	{
		Low.Emplace(FVector2f(0.f, Stop.X * Size.Y), MakeDark(Stop.Y));
	}
	FSlateDrawElement::MakeGradient(Out, Layer + 1, Geometry.ToPaintGeometry(), Low, Orient_Horizontal, ESlateDrawEffect::None);
	return Layer + 1;
}
