#include "UI/Frontend/EvacSettingRowWidget.h"

#include "CommonInputSubsystem.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Framework/Application/SlateApplication.h"
#include "UI/Common/EvacWidgetHelpers.h"

namespace EvacSettingRowWidget
{
	/** Sets a widget's fill share in its horizontal box. Does nothing outside such a box. */
	void SetFillShare(const UWidget* Part, const float Share)
	{
		UHorizontalBoxSlot* PartSlot = IsValid(Part) ? Cast<UHorizontalBoxSlot>(Part->Slot) : nullptr;
		if (IsValid(PartSlot))
		{
			FSlateChildSize Size(ESlateSizeRule::Fill);
			Size.Value = Share;
			PartSlot->SetSize(Size);
		}
	}

	/**
	 * Returns the position of one side of Part along the row, in the row's units, or 0 without a part. Side is 0 for the left
	 * side and 1 for the right one.
	 */
	double GetEdge(const FGeometry& RowGeometry, const UWidget* Part, const float Side)
	{
		if (!IsValid(Part))
		{
			return 0.0;
		}
		const FGeometry& PartGeometry = Part->GetCachedGeometry();
		return RowGeometry.AbsoluteToLocal(PartGeometry.LocalToAbsolute(FVector2D(PartGeometry.GetLocalSize().X * Side, 0.f))).X;
	}
}

void UEvacSettingRowWidget::SetSlider(const float Fraction, const FText& Value)
{
	const float Clamped = FMath::Clamp(Fraction, 0.f, 1.f);
	// The handle is between the two parts, so their fill shares put it in place.
	EvacSettingRowWidget::SetFillShare(FillPart, Clamped);
	EvacSettingRowWidget::SetFillShare(RestPart, 1.f - Clamped);
	UE::Evac::Widgets::SetText(ValueText, Value);
}

void UEvacSettingRowWidget::SetChoice(const FText& Value, const bool bOff /*= false*/)
{
	ValueText->SetText(Value);
	ValueText->SetColorAndOpacity(FSlateColor(bOff ? ValueOffColor : ValueColor));
}

FNavigationReply UEvacSettingRowWidget::NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent,
	const FNavigationReply& InDefaultReply)
{
	// Left and right stop here so the focus stays on the row. Up and down move between the rows.
	const EUINavigation Direction = InNavigationEvent.GetNavigationType();
	if (Direction == EUINavigation::Left || Direction == EUINavigation::Right)
	{
		OnStep.Broadcast(Direction == EUINavigation::Left ? -1 : 1);
		return FNavigationReply::Stop();
	}
	return Super::NativeOnNavigation(MyGeometry, InNavigationEvent, InDefaultReply);
}

TOptional<float> UEvacSettingRowWidget::GetTrackFraction(const float X, const float TrackWidth, const float HandleWidth, const float Slack)
{
	if (TrackWidth <= 0.f || X < -Slack || X > TrackWidth + Slack)
	{
		return {};
	}
	const float Run = TrackWidth - HandleWidth;
	if (Run <= 0.f)
	{
		return FMath::Clamp(X / TrackWidth, 0.f, 1.f);
	}
	return FMath::Clamp((X - HandleWidth * 0.5f) / Run, 0.f, 1.f);
}

TOptional<float> UEvacSettingRowWidget::GetFractionUnderCursor(const float Slack) const
{
	if (!IsValid(Track) || !FSlateApplication::IsInitialized())
	{
		return {};
	}
	const FGeometry& TrackGeometry = Track->GetCachedGeometry();
	const float X = TrackGeometry.AbsoluteToLocal(FSlateApplication::Get().GetCursorPos()).X;
	const float HandleWidth = IsValid(Handle) ? Handle->GetCachedGeometry().GetLocalSize().X : 0.f;
	return GetTrackFraction(X, TrackGeometry.GetLocalSize().X, HandleWidth, Slack);
}

void UEvacSettingRowWidget::NativeOnPressed()
{
	Super::NativeOnPressed();
	// CommonUI turns the gamepad's A into a left click at a cursor parked on the focused widget. The input subsystem marks such a
	// click as simulated.
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer());
	bPressedByMouse = FSlateApplication::IsInitialized()
		&& FSlateApplication::Get().GetPressedMouseButtons().Contains(EKeys::LeftMouseButton)
		&& !(IsValid(Input) && Input->GetIsGamepadSimulatedClick());
	bDragging = false;
	LastPick = -1.f;
	if (bPressedByMouse && IsValid(Track))
	{
		if (const TOptional<float> Fraction = GetFractionUnderCursor(TrackSlack))
		{
			bDragging = true;
			LastPick = Fraction.GetValue();
			OnPick.Broadcast(LastPick);
		}
	}
}

void UEvacSettingRowWidget::NativeOnReleased()
{
	Super::NativeOnReleased();
	bDragging = false;
}

void UEvacSettingRowWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bDragging)
	{
		return;
	}
	if (!FSlateApplication::Get().GetPressedMouseButtons().Contains(EKeys::LeftMouseButton))
	{
		bDragging = false;
		return;
	}
	// Dragged past the track, the handle stays at the nearest end. A smaller move than this is not reported.
	constexpr float SmallestMove = 0.002f;
	const TOptional<float> Fraction = GetFractionUnderCursor(TNumericLimits<float>::Max());
	if (Fraction.IsSet() && !FMath::IsNearlyEqual(Fraction.GetValue(), LastPick, SmallestMove))
	{
		LastPick = Fraction.GetValue();
		OnPick.Broadcast(LastPick);
	}
}

void UEvacSettingRowWidget::NativeOnClicked()
{
	Super::NativeOnClicked();
	const bool bSlider = IsValid(Track);
	if (!bPressedByMouse)
	{
		// Enter or the gamepad's A steps a choice forward. A slider has no next value.
		if (!bSlider)
		{
			OnStep.Broadcast(1);
		}
		return;
	}
	bPressedByMouse = false;
	if (bSlider)
	{
		// The press and the drag have already set it.
		return;
	}
	// A click steps toward the arrow on its side of the value. The row's name is outside the two arrows.
	const FVector2D MousePosition = FSlateApplication::Get().GetCursorPos();
	const FGeometry& RowGeometry = GetCachedGeometry();
	const float X = RowGeometry.AbsoluteToLocal(MousePosition).X;
	using EvacSettingRowWidget::GetEdge;
	if (IsValid(ChevLeft) && IsValid(ChevRight))
	{
		const bool bBeforeArrows = X < GetEdge(RowGeometry, ChevLeft, 0.f) - TrackSlack;
		const bool bPastArrows = X > GetEdge(RowGeometry, ChevRight, 1.f) + TrackSlack;
		if (bBeforeArrows || bPastArrows)
		{
			return;
		}
	}
	const double Middle = (GetEdge(RowGeometry, ValueText, 0.f) + GetEdge(RowGeometry, ValueText, 1.f)) * 0.5;
	OnStep.Broadcast(X < Middle ? -1 : 1);
}

void UEvacSettingRowWidget::OnLookChanged(const bool bShowFocus)
{
	const FLinearColor Accent = bShowFocus ? AccentFocusColor : AccentColor;
	FLinearColor ArrowTint = ArrowColor;
	if (bShowFocus)
	{
		ArrowTint = AccentFocusColor;
	}
	else if (bArrowsOnDemand && !IsMouseOver())
	{
		ArrowTint = FLinearColor::Transparent;
	}
	if (IsValid(FillPart))
	{
		FillPart->SetColorAndOpacity(Accent);
	}
	if (IsValid(Handle))
	{
		Handle->SetColorAndOpacity(Accent);
	}
	for (UImage* Arrow : { ChevLeft.Get(), ChevRight.Get() })
	{
		if (IsValid(Arrow))
		{
			Arrow->SetColorAndOpacity(ArrowTint);
		}
	}
}
