#include "UI/Game/EvacCompassWidget.h"

#include "EvacUIText.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "UI/Game/EvacHUD.h"
#include "UI/Game/EvacHUDStandIn.h"

namespace EvacCompassWidget
{
	/** Angle between two named points, degrees. */
	constexpr float PointDegrees = 45.f;

	/** Angle between two strokes, degrees, and strokes per label. */
	constexpr float StrokeDegrees = 3.75f;
	constexpr int32 StrokesPerLabel = 4;

	/** Angle between two labels, degrees. */
	constexpr int32 LabelDegrees = 15;
	static_assert(StrokeDegrees * StrokesPerLabel == LabelDegrees);

	/** Top of the labels, from the top of the widget. The bearing is one unit lower. */
	constexpr float LabelY = 28.f;
	constexpr float BearingY = LabelY + 1.f;

	/** Fraction of the width over which the scale fades out at each end. */
	constexpr float FadeShare = 0.24f;

	/** Strokes are hidden this close to the center and fully visible this much farther out, to leave room for the pointer. */
	constexpr float PointerRoom = 9.f;
	constexpr float PointerFade = 6.f;

	/** The same for the labels, to leave room for the bearing under the pointer. */
	constexpr float BearingRoom = 26.f;
	constexpr float BearingFade = 14.f;

	struct FStrokeLook
	{
		float Width = 0.f;
		float Height = 0.f;
		float Opacity = 1.f;
	};
	constexpr FStrokeLook LabelStroke{ 2.2f, 12.f, 1.f };
	constexpr FStrokeLook PlainStroke{ 1.3f, 6.f, 0.67f };

	/** Draws strokes and labels, each with a shadow under it. Must not outlive one paint. */
	struct FCompassPainter
	{
		/** The stroke hangs from the top of the widget. X is its center, Opacity is 0 to 1. */
		void DrawStroke(const float X, const FStrokeLook& Look, const FLinearColor& StrokeColor, const float Opacity) const
		{
			for (const bool bShadow : { true, false })
			{
				FLinearColor Color = (bShadow ? Shadow : StrokeColor) * Tint;
				Color.A *= Opacity;
				const float Shift = bShadow ? 1.f : 0.f;
				const FSlateLayoutTransform Corner(FVector2f(X - Look.Width * 0.5f + Shift, Shift));
				const FPaintGeometry Place = Geometry.ToPaintGeometry(FVector2f(Look.Width, Look.Height), Corner);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId, Place, White, ESlateDrawEffect::None, Color);
			}
		}

		/** Opacity is 0 to 1. */
		void DrawLabel(const FVector2f& Middle, const FText& Text, const FSlateFontInfo& Font, const FLinearColor& TextColor,
			const float Opacity) const
		{
			constexpr float ShadowDrop = 1.5f;
			const FVector2f Box(Measure->Measure(Text, Font));
			for (const bool bShadow : { true, false })
			{
				FLinearColor Color = (bShadow ? Shadow : TextColor) * Tint;
				Color.A *= Opacity;
				const float Drop = bShadow ? ShadowDrop : 0.f;
				const FSlateLayoutTransform Corner(FVector2f(Middle.X - Box.X * 0.5f, Middle.Y - Box.Y * 0.5f + Drop));
				const FPaintGeometry Place = Geometry.ToPaintGeometry(Box, Corner);
				FSlateDrawElement::MakeText(OutDrawElements, LayerId, Place, Text, Font, ESlateDrawEffect::None, Color);
			}
		}

		FSlateWindowElementList& OutDrawElements;
		const FGeometry& Geometry;
		int32 LayerId = 0;
		FLinearColor Tint;
		const FSlateBrush* White = nullptr;
		TSharedRef<FSlateFontMeasure> Measure;
		FLinearColor Shadow = FLinearColor(0.f, 0.f, 0.f, 0.7f);
	};

	/**
	 * Draws a soft dark strip behind the scale, because the morning sky is nearly white. Opacity is that of the strip at its
	 * center and TintOpacity that of the whole widget, both 0 to 1.
	 */
	void DrawBackStrip(FSlateWindowElementList& OutDrawElements, const int32 LayerId, const FGeometry& Geometry, const float Opacity,
		const float TintOpacity)
	{
		// The strip starts above the top of the widget and is slightly taller than it.
		constexpr float StripTop = -7.f;
		constexpr float StripExtra = 2.f;
		const FVector2f Size(Geometry.GetLocalSize());
		TArray<FSlateGradientStop> Strip;
		// X is the fraction of the width, Y the opacity there.
		for (const FVector2f& Stop : { FVector2f(0.f, 0.f), FVector2f(0.28f, Opacity), FVector2f(0.72f, Opacity), FVector2f(1.f, 0.f) })
		{
			Strip.Emplace(FVector2f(Stop.X * Size.X, 0.f), FLinearColor(0.003f, 0.005f, 0.006f, Stop.Y * TintOpacity));
		}
		const FSlateLayoutTransform Corner(FVector2f(0.f, StripTop));
		const FPaintGeometry Place = Geometry.ToPaintGeometry(FVector2f(Size.X, Size.Y + StripExtra), Corner);
		FSlateDrawElement::MakeGradient(OutDrawElements, LayerId, Place, Strip, Orient_Vertical, ESlateDrawEffect::None);
	}

	/** Returns the opacity of something this far from the center: 0 within Room, 1 from Room + Fade on. */
	float GetShareOutside(const float FromMiddle, const float Room, const float Fade)
	{
		return FMath::Clamp((FromMiddle - Room) / Fade, 0.f, 1.f);
	}

	/** Returns the degrees wrapped to 0-359. */
	int32 WrapDegrees(const int32 Degrees)
	{
		return ((Degrees % 360) + 360) % 360;
	}
}

void UEvacCompassWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	ScaleLabels.Reset();
	for (int32 Degrees = 0; Degrees < 360; Degrees += EvacCompassWidget::LabelDegrees)
	{
		ScaleLabels.Add(GetBearingText(Degrees));
	}
	UpdateBearing();
}

void UEvacCompassWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const APlayerController* Player = GetOwningPlayer();
	if (const FEvacHUDStill* Still = AEvacHUD::FindStill(Player))
	{
		SetHeading(Still->Heading);
	}
	else if (IsValid(Player))
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		Player->GetPlayerViewPoint(ViewLocation, ViewRotation);
		SetHeading(ViewRotation.Yaw);
	}
}

void UEvacCompassWidget::SetHeading(const float Degrees)
{
	// A smaller turn is not worth a repaint, degrees.
	constexpr float SmallestTurn = 0.05f;
	const float Wanted = FRotator::ClampAxis(Degrees);
	if (FMath::Abs(FMath::FindDeltaAngleDegrees(Heading, Wanted)) < SmallestTurn)
	{
		return;
	}
	Heading = Wanted;
	UpdateBearing();
	if (const TSharedPtr<SWidget> Slate = GetCachedWidget())
	{
		Slate->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

void UEvacCompassWidget::UpdateBearing()
{
	const int32 Bearing = GetShownBearing(Heading, PointSnap);
	if (Bearing != ShownBearing)
	{
		ShownBearing = Bearing;
		BearingText = GetBearingText(Bearing);
	}
}

FText UEvacCompassWidget::GetBearingText(const int32 Degrees)
{
	const int32 Turned = EvacCompassWidget::WrapDegrees(Degrees);
	switch (Turned)
	{
	case 0: return UE_EVAC_UI_TEXT("Compass.N");
	case 45: return UE_EVAC_UI_TEXT("Compass.NE");
	case 90: return UE_EVAC_UI_TEXT("Compass.E");
	case 135: return UE_EVAC_UI_TEXT("Compass.SE");
	case 180: return UE_EVAC_UI_TEXT("Compass.S");
	case 225: return UE_EVAC_UI_TEXT("Compass.SW");
	case 270: return UE_EVAC_UI_TEXT("Compass.W");
	case 315: return UE_EVAC_UI_TEXT("Compass.NW");
	default: return FText::AsNumber(Turned);
	}
}

int32 UEvacCompassWidget::GetShownBearing(const float Degrees, const float Snap)
{
	const int32 Point = FMath::RoundToInt(Degrees / EvacCompassWidget::PointDegrees) * static_cast<int32>(EvacCompassWidget::PointDegrees);
	const int32 Shown = FMath::Abs(Degrees - Point) <= Snap ? Point : FMath::RoundToInt(Degrees);
	return EvacCompassWidget::WrapDegrees(Shown);
}

int32 UEvacCompassWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, const bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	// The editor draws a widget's thumbnail in a box of any size, even an infinite one, and the loop over the scale has to end.
	if (!FMath::IsFinite(Size.X) || Size.X <= 0.f || UnitsPerDegree <= 0.f || ScaleLabels.IsEmpty())
	{
		return LayerId;
	}
	const FLinearColor Tint = InWidgetStyle.GetColorAndOpacityTint();
	const float Middle = Size.X * 0.5f;
	EvacCompassWidget::DrawBackStrip(OutDrawElements, LayerId, AllottedGeometry, BackOpacity, Tint.A);
	++LayerId;

	const EvacCompassWidget::FCompassPainter Painter{ OutDrawElements, AllottedGeometry, LayerId, Tint,
		FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")), FSlateApplication::Get().GetRenderer()->GetFontMeasureService() };
	const float Reach = FMath::Min(Middle / UnitsPerDegree, 180.f);
	constexpr float StrokeDegrees = EvacCompassWidget::StrokeDegrees;
	for (int32 Step = FMath::CeilToInt((Heading - Reach) / StrokeDegrees); Step * StrokeDegrees <= Heading + Reach; ++Step)
	{
		const float X = Middle + (Step * StrokeDegrees - Heading) * UnitsPerDegree;
		const float Opacity = FMath::Clamp(FMath::Min(X, Size.X - X) / FMath::Max(Size.X * EvacCompassWidget::FadeShare, 1.f), 0.f, 1.f);
		const float FromMiddle = FMath::Abs(X - Middle);
		const bool bLabel = Step % EvacCompassWidget::StrokesPerLabel == 0;
		const EvacCompassWidget::FStrokeLook& Look = bLabel ? EvacCompassWidget::LabelStroke : EvacCompassWidget::PlainStroke;
		Painter.DrawStroke(X, Look, LineColor,
			Opacity * Look.Opacity
				* EvacCompassWidget::GetShareOutside(FromMiddle, EvacCompassWidget::PointerRoom, EvacCompassWidget::PointerFade));
		if (bLabel)
		{
			using namespace EvacCompassWidget;
			const float Share = GetShareOutside(FromMiddle, BearingRoom, BearingFade);
			const int32 Label = WrapDegrees(Step / StrokesPerLabel * LabelDegrees) / LabelDegrees;
			Painter.DrawLabel(FVector2f(X, EvacCompassWidget::LabelY), ScaleLabels[Label], LabelFont, LineColor, Opacity * Share);
		}
	}
	Painter.DrawLabel(FVector2f(Middle, EvacCompassWidget::BearingY), BearingText, BearingFont, BearingColor, 1.f);
	if (IsValid(Pointer.GetResourceObject()))
	{
		const FVector2f Box(Pointer.GetImageSize());
		const FSlateLayoutTransform Place(FVector2f(Middle - Box.X * 0.5f, 0.f));
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(Box, Place), &Pointer, ESlateDrawEffect::None,
			Pointer.GetTint(InWidgetStyle) * Tint);
	}
	return LayerId;
}
