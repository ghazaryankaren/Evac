#include "UI/Frontend/EvacSettingsScreenWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Evac.h"
#include "EvacPlayerController.h"
#include "EvacUIText.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Settings/EvacUserSettings.h"
#include "UI/Common/EvacButtonWidget.h"
#include "UI/Common/EvacHintButtonWidget.h"
#include "UI/Common/EvacMenuStyle.h"
#include "UI/Common/EvacRootLayoutWidget.h"
#include "UI/Common/EvacUISettings.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Frontend/EvacSettingRowWidget.h"
#include "UI/Game/EvacHUD.h"

#define LOCTEXT_NAMESPACE "EvacMenu"

namespace EvacSettingsScreenWidget
{
	/** Change of the sensitivity or the volume per press. */
	constexpr float SettingStep = 0.1f;

	/** Rounds to one decimal, as the settings show it. */
	float RoundToTenth(const float Value)
	{
		return FMath::RoundToFloat(Value * 10.f) / 10.f;
	}

	/** Returns a window mode's (EWindowMode) name as the player sees it. */
	FText GetWindowModeName(const int32 Mode)
	{
		switch (Mode)
		{
		case EWindowMode::Fullscreen:
			return LOCTEXT("Fullscreen", "Fullscreen");
		case EWindowMode::WindowedFullscreen:
			return LOCTEXT("Borderless", "Borderless");
		default:
			return LOCTEXT("Windowed", "Windowed");
		}
	}
}

void UEvacSettingsScreenWidget::Open(UEvacRootLayoutWidget* Layout)
{
	if (IsValid(Layout))
	{
		Layout->Push<UEvacSettingsScreenWidget>(UEvacUISettings::Resolve(GetDefault<UEvacUISettings>()->SettingsScreen));
	}
}

void UEvacSettingsScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BindSliders();
	BindChoices();
	BindButtons();
	const bool bInGame = IsInGame();
	UE::Evac::Widgets::ShowOrCollapse(GameBackdrop, bInGame);
	UE::Evac::Widgets::ShowOrCollapse(MenuPlate, !bInGame);
}

void UEvacSettingsScreenWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	// Done on every opening: CommonUI keeps the screen, and in the meantime a key in the main menu or Alt+Enter may have changed
	// what it shows.
	ReadVideo();
	RefreshTexts();
}

void UEvacSettingsScreenWidget::NativeOnDeactivated()
{
	// Before the base class hands the focus to the next screen, because a revert may move it within this one.
	if (IsVideoOnTrial())
	{
		RevertVideo();
	}
	Super::NativeOnDeactivated();
	// A slider moved by the arrow keys is not released.
	OnSliderReleased();
}

void UEvacSettingsScreenWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Null in the main menu, where there is nothing to pause.
	if (AEvacHUD* HUD = AEvacHUD::Get(GetOwningPlayer()))
	{
		HUD->UpdateMenuPause();
	}
	if (IsVideoOnTrial())
	{
		if (GetWorld()->GetRealTimeSeconds() >= VideoTrialEnd)
		{
			RevertVideo();
		}
		RefreshApplyButton();
	}
}

void UEvacSettingsScreenWidget::ReadVideo()
{
	if (const UEvacUserSettings* Settings = UEvacUserSettings::Get())
	{
		WindowMode = Settings->GetFullscreenMode();
		const FIntPoint Current = Settings->GetScreenResolution();
		// The engine appends to the list, and the screen can open more than once.
		Resolutions.Reset();
		UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
		Resolutions.AddUnique(Current);
		Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B)
		{
			return A.X * A.Y < B.X * B.Y;
		});
		ResolutionIndex = Resolutions.IndexOfByKey(Current);
	}
	AppliedWindowMode = WindowMode;
	AppliedResolutionIndex = ResolutionIndex;
}

bool UEvacSettingsScreenWidget::IsInGame() const
{
	return IsValid(GetOwningPlayer()) && GetOwningPlayer()->IsA<AEvacPlayerController>();
}

void UEvacSettingsScreenWidget::BindSliders()
{
	SensitivityRow->SetLabel(LOCTEXT("Sensitivity", "Mouse sensitivity"));
	SensitivityRow->OnStep.AddWeakLambda(this, [this](int32 Step)
	{
		ChangeSensitivity(EvacSettingsScreenWidget::SettingStep * Step);
	});
	SensitivityRow->OnPick.AddUObject(this, &UEvacSettingsScreenWidget::OnSensitivityPicked);
	SensitivityRow->OnReleased().AddUObject(this, &UEvacSettingsScreenWidget::OnSliderReleased);

	VolumeRow->SetLabel(LOCTEXT("Volume", "Volume"));
	VolumeRow->OnStep.AddWeakLambda(this, [this](int32 Step)
	{
		ChangeVolume(EvacSettingsScreenWidget::SettingStep * Step);
	});
	VolumeRow->OnPick.AddUObject(this, &UEvacSettingsScreenWidget::OnVolumePicked);
	VolumeRow->OnReleased().AddUObject(this, &UEvacSettingsScreenWidget::OnSliderReleased);
}

void UEvacSettingsScreenWidget::BindChoices()
{
	WindowRow->SetLabel(UE_EVAC_UI_TEXT("Settings.Window"));
	WindowRow->OnStep.AddUObject(this, &UEvacSettingsScreenWidget::OnWindowModeStep);

	ResolutionRow->SetLabel(UE_EVAC_UI_TEXT("Settings.Resolution"));
	ResolutionRow->OnStep.AddUObject(this, &UEvacSettingsScreenWidget::OnResolutionStep);

	for (int32 Index = 0; Index < static_cast<int32>(EEvacOption::Count); ++Index)
	{
		const EEvacOption Option = static_cast<EEvacOption>(Index);
		const FName Name(*(StaticEnum<EEvacOption>()->GetNameStringByValue(Index) + TEXT("Row")));
		if (UEvacSettingRowWidget* Row = Cast<UEvacSettingRowWidget>(WidgetTree->FindWidget(Name)))
		{
			Row->SetLabel(FEvacOptions::GetLabel(Option));
			Row->OnStep.AddWeakLambda(this, [this, Option](int32 Step)
			{
				StepOption(Option, Step);
			});
			OptionRows.Add({ Option, Row });
		}
	}
}

void UEvacSettingsScreenWidget::BindButtons()
{
	ApplyButton->OnClicked().AddUObject(this, &UEvacSettingsScreenWidget::OnApplyVideoClicked);
	DoneButton->SetLabel(UE_EVAC_UI_TEXT("Settings.Done"));
	DoneButton->OnClicked().AddUObject(this, &UEvacSettingsScreenWidget::HandleBackAction);
}

void UEvacSettingsScreenWidget::SetupHints()
{
	AddBackHint(UE_EVAC_UI_TEXT("Hint.Back"));
	AddHint(EEvacHintKey::LeftRight, UE_EVAC_UI_TEXT("Hint.Change"));
	AddHint(EEvacHintKey::Accept, UE_EVAC_UI_TEXT("Hint.Select"));
}

UWidget* UEvacSettingsScreenWidget::NativeGetDesiredFocusTarget() const
{
	return SensitivityRow;
}

void UEvacSettingsScreenWidget::RefreshTexts()
{
	RefreshSliders();
	RefreshVideo();
	RefreshOptions();
	RefreshApplyButton();
}

void UEvacSettingsScreenWidget::RefreshApplyButton()
{
	if (IsVideoOnTrial())
	{
		const int32 SecondsLeft = FMath::Max(0, FMath::CeilToInt32(VideoTrialEnd - GetWorld()->GetRealTimeSeconds()));
		ApplyButton->SetLabel(FText::Format(LOCTEXT("KeepVideo", "Keep the screen settings ({0})"), SecondsLeft));
		ApplyButton->SetIsEnabled(true);
		return;
	}
	ApplyButton->SetLabel(LOCTEXT("Apply", "Apply the screen settings"));
	ApplyButton->SetIsEnabled(WindowMode != AppliedWindowMode || ResolutionIndex != AppliedResolutionIndex);
}

void UEvacSettingsScreenWidget::RefreshSliders()
{
	const UEvacUserSettings* Settings = UEvacUserSettings::Get();
	if (!IsValid(Settings))
	{
		return;
	}
	const float Sensitivity = Settings->GetMouseSensitivity();
	FNumberFormattingOptions OneDigit;
	OneDigit.SetMinimumFractionalDigits(1).SetMaximumFractionalDigits(1);
	const FText SensitivityValue = FText::AsNumber(Sensitivity, &OneDigit);
	const FVector2f Range(UEvacUserSettings::MinMouseSensitivity, UEvacUserSettings::MaxMouseSensitivity);
	SensitivityRow->SetSlider(FMath::GetRangePct(Range.X, Range.Y, Sensitivity), SensitivityValue);
	const FText VolumeValue = FText::Format(LOCTEXT("Percent", "{0}%"), FMath::RoundToInt(Settings->GetMasterVolume() * 100.f));
	VolumeRow->SetSlider(Settings->GetMasterVolume(), VolumeValue);
}

void UEvacSettingsScreenWidget::RefreshVideo()
{
	const FText ModeName = EvacSettingsScreenWidget::GetWindowModeName(WindowMode);
	const FIntPoint Size = Resolutions.IsValidIndex(ResolutionIndex) ? Resolutions[ResolutionIndex] : FIntPoint::ZeroValue;
	const FNumberFormattingOptions& Plain = FNumberFormattingOptions::DefaultNoGrouping();
	const FText SizeName = FText::Format(LOCTEXT("ResolutionValue", "{0} x {1}"), FText::AsNumber(Size.X, &Plain),
		FText::AsNumber(Size.Y, &Plain));
	WindowRow->SetChoice(ModeName);
	ResolutionRow->SetChoice(SizeName);
}

void UEvacSettingsScreenWidget::RefreshOptions()
{
	for (const FOptionRow& Each : OptionRows)
	{
		const FText Value = FEvacOptions::GetValue(Each.Option);
		if (UEvacSettingRowWidget* Row = Each.Row.Get())
		{
			Row->SetChoice(Value, Value.EqualTo(UE_EVAC_UI_TEXT("Option.Off")));
		}
	}
}

void UEvacSettingsScreenWidget::ChangeSensitivity(const float Change)
{
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get())
	{
		Settings->SetMouseSensitivity(EvacSettingsScreenWidget::RoundToTenth(Settings->GetMouseSensitivity() + Change));
	}
	RefreshTexts();
}

void UEvacSettingsScreenWidget::ChangeVolume(const float Change)
{
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get())
	{
		Settings->SetMasterVolume(EvacSettingsScreenWidget::RoundToTenth(Settings->GetMasterVolume() + Change));
	}
	RefreshTexts();
}

void UEvacSettingsScreenWidget::OnSensitivityPicked(const float Fraction)
{
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get())
	{
		const FVector2f Range(UEvacUserSettings::MinMouseSensitivity, UEvacUserSettings::MaxMouseSensitivity);
		Settings->SetMouseSensitivity(EvacSettingsScreenWidget::RoundToTenth(FMath::Lerp(Range.X, Range.Y, Fraction)));
	}
	RefreshTexts();
}

void UEvacSettingsScreenWidget::OnVolumePicked(const float Fraction)
{
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get())
	{
		Settings->SetMasterVolume(EvacSettingsScreenWidget::RoundToTenth(Fraction));
	}
	RefreshTexts();
}

void UEvacSettingsScreenWidget::OnSliderReleased() const
{
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get())
	{
		Settings->SaveSettings();
	}
}

void UEvacSettingsScreenWidget::StepOption(const EEvacOption Option, const int32 Step)
{
	FEvacOptions::Step(Option, Step);
	RefreshTexts();
}

void UEvacSettingsScreenWidget::OnWindowModeStep(const int32 Step)
{
	// EWindowMode values: fullscreen, borderless, windowed.
	constexpr int32 ModeCount = 3;
	WindowMode = (WindowMode + Step + ModeCount) % ModeCount;
	RefreshTexts();
}

void UEvacSettingsScreenWidget::OnResolutionStep(const int32 Step)
{
	if (!Resolutions.IsEmpty())
	{
		ResolutionIndex = (ResolutionIndex + Step + Resolutions.Num()) % Resolutions.Num();
	}
	RefreshTexts();
}

void UEvacSettingsScreenWidget::OnApplyVideoClicked()
{
	if (IsVideoOnTrial())
	{
		KeepVideo();
	}
	else
	{
		ApplyVideo();
	}
	RefreshTexts();
}

void UEvacSettingsScreenWidget::ApplyVideo()
{
	// Long enough for a monitor to switch modes and for the player to find the button, s.
	constexpr double TrialTime = 15.0;
	UEvacUserSettings* Settings = UEvacUserSettings::Get();
	if (!IsValid(Settings))
	{
		return;
	}
	const bool bPicked = Resolutions.IsValidIndex(ResolutionIndex);
	const FIntPoint Resolution = bPicked ? Resolutions[ResolutionIndex] : Settings->GetScreenResolution();
	Settings->TryVideoMode(static_cast<EWindowMode::Type>(WindowMode), Resolution);
	UE_LOG(LogEvac, Log, TEXT("Settings: the window mode %d at %s applied"), WindowMode, *Resolution.ToString());
	AppliedWindowMode = WindowMode;
	AppliedResolutionIndex = ResolutionIndex;
	VideoTrialEnd = GetWorld()->GetRealTimeSeconds() + TrialTime;
}

void UEvacSettingsScreenWidget::KeepVideo()
{
	VideoTrialEnd = 0.0;
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get())
	{
		Settings->KeepVideoMode();
		Settings->SaveSettings();
	}
	MoveFocusOffApply();
}

void UEvacSettingsScreenWidget::RevertVideo()
{
	VideoTrialEnd = 0.0;
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get())
	{
		Settings->UndoVideoMode();
		UE_LOG(LogEvac, Log, TEXT("Settings: nobody kept the window mode, back to %s"), *Settings->GetScreenResolution().ToString());
	}
	MoveFocusOffApply();
	ReadVideo();
	RefreshTexts();
}

void UEvacSettingsScreenWidget::MoveFocusOffApply()
{
	if (UE::Evac::Menu::HasFocus(ApplyButton))
	{
		ResolutionRow->SetFocus();
	}
}

#undef LOCTEXT_NAMESPACE
