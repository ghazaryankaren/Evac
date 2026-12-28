#include "UI/Game/EvacHitArcsWidget.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/World.h"
#include "EvacPlayerController.h"
#include "Rendering/DrawElements.h"
#include "UI/Game/EvacHUD.h"
#include "UI/Game/EvacHUDStandIn.h"

namespace EvacHitArcsWidget
{
	struct FStroke
	{
		float Radius = 0.f;
		float Width = 0.f;
		float HalfSpan = 0.f;
		FLinearColor Color = FLinearColor::White;
		float Opacity = 1.f;
	};

	/** Tint is the color and opacity of the whole widget. */
	void DrawArc(FSlateWindowElementList& OutDrawElements, const int32 LayerId, const FGeometry& Geometry, const FLinearColor& Tint,
		const FEvacHitArc& Arc, const FStroke& Stroke)
	{
		// Straight segments per arc.
		constexpr int32 Steps = 16;
		const FVector2f Middle = FVector2f(Geometry.GetLocalSize()) * 0.5f;
		TArray<FVector2f> Points;
		TArray<FLinearColor> Colors;
		Points.Reserve(Steps + 1);
		Colors.Reserve(Steps + 1);
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			const float Along = 2.f * Step / Steps - 1.f;
			const float Turn = FMath::DegreesToRadians(Arc.Angle + Along * Stroke.HalfSpan);
			Points.Emplace(Middle + FVector2f(FMath::Sin(Turn), -FMath::Cos(Turn)) * Stroke.Radius);
			FLinearColor PointColor = Stroke.Color * Tint;
			PointColor.A *= Stroke.Opacity * Arc.Strength * (1.f - FMath::Square(Along));
			Colors.Add(PointColor);
		}
		// Slate takes line thickness in screen pixels and everything else in layout units.
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Geometry.ToPaintGeometry(), MoveTemp(Points), MoveTemp(Colors),
			ESlateDrawEffect::None, FLinearColor::White, /*bAntialias=*/true, Stroke.Width * Geometry.Scale);
	}
}

const AEvacSurvivorCharacter* UEvacHitArcsWidget::GetSurvivor() const
{
	const AEvacPlayerController* Player = Cast<AEvacPlayerController>(GetOwningPlayer());
	return IsValid(Player) ? Player->GetSurvivorCharacter() : nullptr;
}

void UEvacHitArcsWidget::NoteHit(const FVector& From)
{
	const AEvacSurvivorCharacter* Survivor = GetSurvivor();
	if (IsValid(Survivor))
	{
		Marks.Note(From, Survivor->GetActorLocation(), GetWorld()->GetTimeSeconds());
	}
}

void UEvacHitArcsWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (const FEvacHUDStill* Still = AEvacHUD::FindStill(GetOwningPlayer()))
	{
		SetArcs(Still->HitArcs);
		return;
	}
	TArray<FEvacHitArc> NewArcs;
	const AEvacSurvivorCharacter* Survivor = GetSurvivor();
	if (IsValid(Survivor) && Marks.Num() > 0)
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		GetOwningPlayer()->GetPlayerViewPoint(ViewLocation, ViewRotation);
		Marks.GetArcs(Survivor->GetActorLocation(), ViewRotation.Yaw, GetWorld()->GetTimeSeconds(), NewArcs);
	}
	SetArcs(NewArcs);
}

void UEvacHitArcsWidget::SetArcs(const TArray<FEvacHitArc>& InArcs)
{
	if (Arcs == InArcs)
	{
		return;
	}
	Arcs = InArcs;
	if (const TSharedPtr<SWidget> Slate = GetCachedWidget())
	{
		Slate->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

int32 UEvacHitArcsWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, const bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	// The editor draws a widget's thumbnail in a box of any size, even an infinite one.
	if (Arcs.IsEmpty() || !FMath::IsFinite(Size.X) || !FMath::IsFinite(Size.Y) || Size.X <= 0.f || Size.Y <= 0.f)
	{
		return LayerId;
	}
	const FLinearColor Tint = InWidgetStyle.GetColorAndOpacityTint();

	// The shadow is wider than the arc. Without it the arc gets lost against a nearly white sky.
	constexpr float ShadeExtraWidth = 4.f;
	constexpr float ShadeExtraSpan = 1.f;
	constexpr float ShadeOpacity = 0.5f;
	const EvacHitArcsWidget::FStroke Shade{
		Radius, Thickness + ShadeExtraWidth, HalfSpan + ShadeExtraSpan, FLinearColor::Black, ShadeOpacity
	};
	const EvacHitArcsWidget::FStroke Main{ Radius, Thickness, HalfSpan, ArcColor, 1.f };

	// A thin, shorter line inside the arc.
	constexpr float InnerGap = 3.f;
	constexpr float InnerWidth = 1.5f;
	constexpr float InnerSpanShare = 0.6f;
	constexpr float InnerOpacity = 0.7f;
	const EvacHitArcsWidget::FStroke Inner{ Radius - Thickness - InnerGap, InnerWidth, HalfSpan * InnerSpanShare, ArcColor, InnerOpacity };
	for (const FEvacHitArc& Arc : Arcs)
	{
		EvacHitArcsWidget::DrawArc(OutDrawElements, LayerId, AllottedGeometry, Tint, Arc, Shade);
	}
	++LayerId;
	for (const FEvacHitArc& Arc : Arcs)
	{
		EvacHitArcsWidget::DrawArc(OutDrawElements, LayerId, AllottedGeometry, Tint, Arc, Main);
		EvacHitArcsWidget::DrawArc(OutDrawElements, LayerId, AllottedGeometry, Tint, Arc, Inner);
	}
	return LayerId;
}
