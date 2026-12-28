#include "UI/Common/EvacWidgetHelpers.h"

#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Engine/Texture2D.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

namespace UE::Evac::Widgets
{
	void ShowOrCollapse(UWidget* Widget, const bool bShow)
	{
		if (IsValid(Widget))
		{
			Widget->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	}

	void ShowOrHide(UWidget* Widget, const bool bShow)
	{
		if (IsValid(Widget))
		{
			Widget->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		}
	}

	void SetText(UTextBlock* TextBlock, const FText& Text)
	{
		if (IsValid(TextBlock))
		{
			TextBlock->SetText(Text);
		}
	}

	void SetTextIfChanged(UTextBlock* TextBlock, const FText& Text)
	{
		if (IsValid(TextBlock) && !TextBlock->GetText().EqualTo(Text))
		{
			TextBlock->SetText(Text);
		}
	}

	FSlateBrush MakeRoundBrush(const FVector2f& Size)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
		Brush.OutlineSettings.Width = 0.f;
		Brush.ImageSize = Size;
		return Brush;
	}

	FSlateFontInfo MakeFont(const UObject* Font, const float Points, const FName Face)
	{
		FSlateFontInfo Info;
		Info.FontObject = Font;
		Info.TypefaceFontName = IsValid(Font) ? Face : NAME_None;
		Info.Size = Points;
		return Info;
	}

	float LimitEntranceStep(const float DeltaTime)
	{
		constexpr float LongestStep = 0.05f;
		return FMath::Min(DeltaTime, LongestStep);
	}

	float EaseEntrance(const float Share)
	{
		// The design's curve is cubic-bezier(.18, .77, .26, 1). One minus the fourth power is a close match.
		constexpr float Power = 4.f;
		return 1.f - FMath::Pow(1.f - FMath::Clamp(Share, 0.f, 1.f), Power);
	}

	void ShowEntrance(UWidget* Part, const float Share, const FVector2D& From)
	{
		if (IsValid(Part))
		{
			const float In = EaseEntrance(Share);
			Part->SetRenderOpacity(In);
			Part->SetRenderTranslation(From * (1.0 - In));
		}
	}

	FText MakeTwoDigits(const int32 Number)
	{
		FNumberFormattingOptions TwoDigits;
		TwoDigits.MinimumIntegralDigits = 2;
		return FText::AsNumber(Number, &TwoDigits);
	}

#if WITH_EDITOR
	void WarnIfNotSet(IWidgetCompilerLog& CompileLog, const UTexture2D* Picture, const FName PropertyName)
	{
		if (!IsValid(Picture))
		{
			CompileLog.Warning(FText::Format(NSLOCTEXT("EvacWidgets", "NoPicture", "{0} is not set, so nothing is drawn in its place."),
				FText::FromName(PropertyName)));
		}
	}
#endif
}
