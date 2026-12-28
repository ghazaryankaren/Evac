#include "UI/Common/EvacButtonWidget.h"

#include "Audio/EvacAudioSettings.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UI/Common/EvacScreenWidget.h"
#include "UI/Common/EvacWidgetHelpers.h"

namespace EvacButtonWidget
{
	/** A menu row getting the focus: how long each part takes to get into place, s, and the scale it starts from. */
	constexpr float PlateSeconds = 0.23f;
	constexpr float PlateFromWidth = 0.65f;
	constexpr float MarkSeconds = 0.35f;
	constexpr float MarkFromHeight = 0.12f;
	constexpr float IconSeconds = 0.24f;
	constexpr float IconGrowth = 0.1f;

	/** The chevron: slide and fade-in times, s, and how far to the left it starts. */
	constexpr float ChevronSeconds = 0.3f;
	constexpr float ChevronFadeSeconds = 0.17f;
	constexpr float ChevronFrom = -19.f;

	/**
	 * Once in place, the chevron is nudged at the end of every period: the period, s, the fraction at rest, the fraction nudging,
	 * and the reach in layout units.
	 */
	constexpr float NudgePeriod = 2.2f;
	constexpr float NudgeRest = 0.74f;
	constexpr float NudgeShare = 0.26f;
	constexpr float NudgeReach = 4.6f;

	/** Returns the chevron's nudge this long after the focus came, s. */
	float GetNudge(const float Seconds)
	{
		const float Beat = FMath::Fmod(Seconds, NudgePeriod) / NudgePeriod;
		const bool bNudged = Seconds > NudgePeriod && Beat > NudgeRest;
		return bNudged ? NudgeReach * FMath::Sin(UE_PI * (Beat - NudgeRest) / NudgeShare) : 0.f;
	}
}

void UEvacButtonWidget::SetLabel(const FText& InLabel)
{
	UE::Evac::Widgets::SetText(Label, InLabel);
}

void UEvacButtonWidget::SetLabelOpacity(const float Opacity)
{
	if (IsValid(Label))
	{
		Label->SetRenderOpacity(Opacity);
	}
}

void UEvacButtonWidget::SetIcon(UTexture2D* Texture)
{
	if (!IsValid(Icon))
	{
		return;
	}
	if (IsValid(Texture) && Icon->GetBrush().GetResourceObject() != Texture)
	{
		// Set only the texture, to keep the size from the widget blueprint.
		Icon->SetBrushResourceObject(Texture);
	}
	UE::Evac::Widgets::ShowOrCollapse(Icon, IsValid(Texture));
}

void UEvacButtonWidget::SetRowLine(const bool bShow)
{
	bRowLine = bShow;
	UpdateLook();
}

void UEvacButtonWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIcon(IconTexture);
	if (bMenuRow)
	{
		ShowRow(0.f);
	}
	UpdateLook();
}

void UEvacButtonWidget::NativeOnHovered()
{
	Super::NativeOnHovered();
	bMouseOver = true;
	if ((bMenuRow || bFocusOnHover) && !bFocused && GetIsEnabled())
	{
		SetFocus();
	}
	PlayHoverOnce();
	UpdateLook();
}

void UEvacButtonWidget::NativeOnUnhovered()
{
	Super::NativeOnUnhovered();
	bMouseOver = false;
	bHoverSoundPlayed = bFocused;
	UpdateLook();
}

void UEvacButtonWidget::NativeOnClicked()
{
	Super::NativeOnClicked();
	constexpr float ClickVolume = 0.8f;
	UGameplayStatics::PlaySound2D(this, GetDefault<UEvacAudioSettings>()->ButtonClick.Get(), ClickVolume);
}

void UEvacButtonWidget::NativeOnPressed()
{
	Super::NativeOnPressed();
	bHeld = true;
	UpdateLook();
}

void UEvacButtonWidget::NativeOnReleased()
{
	Super::NativeOnReleased();
	bHeld = false;
	UpdateLook();
}

void UEvacButtonWidget::NativeOnEnabled()
{
	Super::NativeOnEnabled();
	UpdateLook();
}

void UEvacButtonWidget::NativeOnDisabled()
{
	Super::NativeOnDisabled();
	UpdateLook();
}

void UEvacButtonWidget::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnAddedToFocusPath(InFocusEvent);
	bFocused = true;
	if (UEvacScreenWidget* Screen = GetIsFocusable() ? GetTypedOuter<UEvacScreenWidget>() : nullptr)
	{
		Screen->RememberFocus(this);
		if (InFocusEvent.GetCause() == EFocusCause::Mouse)
		{
			Screen->NoteMouse();
		}
	}
	PlayHoverOnce();
	UpdateLook();
}

void UEvacButtonWidget::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnRemovedFromFocusPath(InFocusEvent);
	bFocused = false;
	bHoverSoundPlayed = bMouseOver;
	UpdateLook();
}

void UEvacButtonWidget::PlayHoverOnce()
{
	// With a gamepad CommonUI moves the cursor onto the focused button, so the focus and the hover arrive together.
	if (!bHoverSoundPlayed)
	{
		bHoverSoundPlayed = true;
		constexpr float HoverVolume = 0.6f;
		UGameplayStatics::PlaySound2D(this, GetDefault<UEvacAudioSettings>()->ButtonHover.Get(), HoverVolume);
	}
}

bool UEvacButtonWidget::IsFocusSeen() const
{
	if (!bFocused)
	{
		return false;
	}
	// A button that takes the focus on hover always shows it, because it is the selected one for the mouse too.
	const bool bChosenByHover = bMenuRow || bFocusOnHover;
	const UEvacScreenWidget* Screen = bChosenByHover ? nullptr : GetTypedOuter<UEvacScreenWidget>();
	return !IsValid(Screen) || Screen->ShouldShowFocus();
}

UEvacButtonWidget::FLook UEvacButtonWidget::ChooseLook(const bool bFocusSeen) const
{
	// Strength of the light over the plate, 0 to 1.
	constexpr float PressedLight = 0.22f;
	constexpr float ChosenLight = 0.13f;
	FLook Look;
	Look.Plate = IdleColor;
	Look.Text = TextColor;
	if (!GetIsEnabled())
	{
		Look.Plate = DisabledColor;
		Look.Text = TextDisabledColor;
	}
	else if (bHeld)
	{
		Look.Plate = PressedColor;
		Look.Text = TextOnSignalColor;
		Look.Light = PressedLight;
	}
	else if (bFocusSeen)
	{
		Look.Plate = FocusColor;
		Look.Text = TextOnSignalColor;
		// A row has its plate only in focus. Other buttons may be orange at rest too, so the light shows the focus.
		Look.Light = bMenuRow ? 0.f : ChosenLight;
	}
	else if (bMouseOver)
	{
		Look.Plate = HoverColor;
		Look.Text = TextHoverColor.A > 0.f ? TextHoverColor : TextColor;
		Look.Light = ChosenLight;
	}
	if (OwnPlate.IsSet() && GetIsEnabled())
	{
		Look.Plate = OwnPlate.GetValue();
	}
	return Look;
}

void UEvacButtonWidget::StartFade(const FLook& Look)
{
	if (!bLookShown || LookFadeTime <= 0.f)
	{
		// Show the first look right away: the buttons of a new screen must not fade in one by one.
		bLookShown = true;
		LookTime = -1.f;
		ToPlate = Look.Plate;
		ToText = Look.Text;
		ToLight = Look.Light;
		ShowColors(Look.Plate, Look.Text, Look.Light);
	}
	else if (!Look.Plate.Equals(ToPlate) || !Look.Text.Equals(ToText) || Look.Light != ToLight)
	{
		FromPlate = ShownPlate;
		FromText = ShownText;
		FromLight = ShownLight;
		ToPlate = Look.Plate;
		ToText = Look.Text;
		ToLight = Look.Light;
		LookTime = 0.f;
	}
}

void UEvacButtonWidget::UpdateLook()
{
	const bool bSeen = IsFocusSeen();
	StartFade(ChooseLook(bSeen));
	const bool bShowFocus = bSeen && GetIsEnabled();
	if (bMenuRow)
	{
		if (!bShowFocus)
		{
			RowTime = -1.f;
			ShowRow(0.f);
		}
		else if (RowTime < 0.f)
		{
			RowTime = 0.f;
		}
	}
	UE::Evac::Widgets::ShowOrHide(Chevron, bShowFocus);
	UE::Evac::Widgets::ShowOrHide(FocusMark, bShowFocus);
	if (bMenuRow)
	{
		UE::Evac::Widgets::ShowOrHide(RowLine, bRowLine && !bShowFocus);
	}
	OnLookChanged(bShowFocus);
}

void UEvacButtonWidget::ShowColors(const FLinearColor& Plate, const FLinearColor& Text, const float Light)
{
	ShownPlate = Plate;
	ShownText = Text;
	ShownLight = Light;
	Background->SetColorAndOpacity(Plate);
	if (IsValid(Lift))
	{
		Lift->SetRenderOpacity(Light);
	}
	if (IsValid(Grain))
	{
		Grain->SetRenderOpacity(Plate.A);
	}
	if (IsValid(Label))
	{
		Label->SetColorAndOpacity(FSlateColor(Text));
	}
	if (IsValid(Icon))
	{
		Icon->SetColorAndOpacity(Text);
	}
	if (IsValid(Chevron))
	{
		Chevron->SetColorAndOpacity(Text);
	}
}

void UEvacButtonWidget::ShowRow(const float Seconds)
{
	using UE::Evac::Widgets::EaseEntrance;
	const float PlateWidth = FMath::Lerp(EvacButtonWidget::PlateFromWidth, 1.f, EaseEntrance(Seconds / EvacButtonWidget::PlateSeconds));
	for (UImage* Part : { Background.Get(), Grain.Get(), Lift.Get() })
	{
		if (IsValid(Part))
		{
			Part->SetRenderTransformPivot(FVector2D(0.f, 0.5f));
			Part->SetRenderScale(FVector2D(PlateWidth, 1.f));
		}
	}
	if (IsValid(FocusMark))
	{
		const float MarkHeight = FMath::Lerp(EvacButtonWidget::MarkFromHeight, 1.f, EaseEntrance(Seconds / EvacButtonWidget::MarkSeconds));
		FocusMark->SetRenderScale(FVector2D(1.f, MarkHeight));
	}
	if (IsValid(Chevron))
	{
		const float Away = 1.f - EaseEntrance(Seconds / EvacButtonWidget::ChevronSeconds);
		Chevron->SetRenderTranslation(FVector2D(EvacButtonWidget::ChevronFrom * Away + EvacButtonWidget::GetNudge(Seconds), 0.f));
		Chevron->SetRenderOpacity(FMath::Clamp(Seconds / EvacButtonWidget::ChevronFadeSeconds, 0.f, 1.f));
	}
	if (IsValid(Icon))
	{
		const float Growth = Seconds > 0.f ? EvacButtonWidget::IconGrowth * EaseEntrance(Seconds / EvacButtonWidget::IconSeconds) : 0.f;
		Icon->SetRenderScale(FVector2D(1.f + Growth));
	}
}

void UEvacButtonWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (RowTime >= 0.f)
	{
		RowTime += InDeltaTime;
		ShowRow(RowTime);
	}
	if (LookTime < 0.f)
	{
		return;
	}
	LookTime += InDeltaTime;
	const float Alpha = FMath::Clamp(LookTime / LookFadeTime, 0.f, 1.f);
	ShowColors(FMath::Lerp(FromPlate, ToPlate, Alpha), FMath::Lerp(FromText, ToText, Alpha), FMath::Lerp(FromLight, ToLight, Alpha));
	if (Alpha >= 1.f)
	{
		LookTime = -1.f;
	}
}
