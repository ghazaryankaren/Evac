#include "UI/Frontend/EvacMainMenuScreenWidget.h"

#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "EvacUIText.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Online/EvacSessionSubsystem.h"
#include "Settings/EvacUserSettings.h"
#include "UI/Common/EvacButtonWidget.h"
#include "UI/Common/EvacHintButtonWidget.h"
#include "UI/Common/EvacInputHintsWidget.h"
#include "UI/Common/EvacRootLayoutWidget.h"
#include "UI/Common/EvacToastWidget.h"
#include "UI/Common/EvacUISettings.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Frontend/EvacJoinScreenWidget.h"
#include "UI/Frontend/EvacQuitScreenWidget.h"
#include "UI/Frontend/EvacSettingsScreenWidget.h"

#define LOCTEXT_NAMESPACE "EvacMenu"

namespace EvacMainMenuScreenWidget
{
	constexpr float LogoSeconds = 0.73f;
	constexpr double LogoFromScale = 1.045;

	/** The rows come in one after another: the delay before the first one and between two of them, s. */
	constexpr float FirstRowDelay = 0.12f;
	constexpr float RowDelay = 0.06f;

	/** Level of the wave's material at the lowest audible volume, 0 to 1. */
	constexpr float LowestWaveLevel = 0.8f;
}

void UEvacMainMenuScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BindButtons();
}

void UEvacMainMenuScreenWidget::BindButtons()
{
	// These buttons need their text set too, because in the widget blueprint they are copies of one button widget.
	HostButton->SetLabel(LOCTEXT("Host", "Host a game"));
	HostButton->OnClicked().AddUObject(this, &UEvacMainMenuScreenWidget::OnHostClicked);

	JoinButton->SetLabel(UE_EVAC_UI_TEXT("Menu.Join"));
	JoinButton->OnClicked().AddUObject(this, &UEvacMainMenuScreenWidget::OnJoinClicked);

	SettingsButton->SetLabel(LOCTEXT("Settings", "Settings"));
	SettingsButton->OnClicked().AddUObject(this, &UEvacMainMenuScreenWidget::OnSettingsClicked);

	QuitButton->SetLabel(LOCTEXT("Quit", "Quit"));
	QuitButton->SetRowLine(false);
	QuitButton->OnClicked().AddUObject(this, &UEvacMainMenuScreenWidget::OnQuitClicked);

	SoundButton->SetLabel(INVTEXT("M"));
	SoundButton->SetIsFocusable(false);
	SoundButton->OnClicked().AddUObject(this, &UEvacMainMenuScreenWidget::OnSoundClicked);
	RefreshSound();

	// The field handles Esc itself, so NativeOnHandleBackAction is not called for it.
	NameBox->SetRevertTextOnEscape(true);
	NameBox->OnTextCommitted.AddUniqueDynamic(this, &UEvacMainMenuScreenWidget::OnNameCommitted);
}

void UEvacMainMenuScreenWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	RefreshSound();
	// Done on every opening: the settings may have changed the language, and the default name with it.
	ShowSavedName();
	bOpenedOnMessage = false;
	if (UEvacSessionSubsystem* Sessions = UEvacSessionSubsystem::Get(this))
	{
		bOpenedOnMessage = Sessions->HasMenuMessage();
		OnMenuMessage();
		if (!Sessions->OnMenuMessage.IsBoundToObject(this))
		{
			Sessions->OnMenuMessage.AddUObject(this, &UEvacMainMenuScreenWidget::OnMenuMessage);
		}
	}
}

void UEvacMainMenuScreenWidget::NativeDestruct()
{
	if (UEvacSessionSubsystem* Sessions = UEvacSessionSubsystem::Get(this))
	{
		Sessions->OnMenuMessage.RemoveAll(this);
	}
	Super::NativeDestruct();
}

void UEvacMainMenuScreenWidget::SetupHints()
{
	if (UEvacInputHintsWidget* Row = GetHints())
	{
		Row->ClearHints();
	}
	if (bEditingName)
	{
		AddHint(EEvacHintKey::Back, UE_EVAC_UI_TEXT("Hint.Cancel"));
		AddHint(EEvacHintKey::Accept, UE_EVAC_UI_TEXT("Hint.Confirm"));
	}
	else
	{
		AddHint(EEvacHintKey::UpDown, UE_EVAC_UI_TEXT("Hint.Navigate"));
		AddHint(EEvacHintKey::Accept, UE_EVAC_UI_TEXT("Hint.Select"));
	}
}

FReply UEvacMainMenuScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::M && !InKeyEvent.IsRepeat() && !bEditingName)
	{
		OnSoundClicked();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UEvacMainMenuScreenWidget::OnSoundClicked()
{
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get())
	{
		const bool bMutes = Settings->GetMasterVolume() > 0.f;
		Settings->SetMuted(bMutes);
		Settings->SaveSettings();
		const FText Notice = bMutes ? UE_EVAC_UI_TEXT("Notice.AudioMuted") : UE_EVAC_UI_TEXT("Notice.AudioOn");
		NoticeToast->ShowMessage(Notice, EEvacMessageKind::News);
	}
	RefreshSound();
}

void UEvacMainMenuScreenWidget::ShowIntro(const float Seconds)
{
	Super::ShowIntro(Seconds);
	if (UCanvasPanelSlot* Window = Cast<UCanvasPanelSlot>(LogoClip->Slot))
	{
		if (LogoSize.IsZero())
		{
			LogoSize = Window->GetSize();
		}
		const float Open = UE::Evac::Widgets::EaseEntrance(Seconds / EvacMainMenuScreenWidget::LogoSeconds);
		Window->SetSize(FVector2D(LogoSize.X * Open, LogoSize.Y));
		Logo->SetRenderScale(FVector2D(FMath::Lerp(EvacMainMenuScreenWidget::LogoFromScale, 1.0, Open)));
	}
	float Delay = EvacMainMenuScreenWidget::FirstRowDelay;
	for (UEvacButtonWidget* Row : { HostButton.Get(), JoinButton.Get(), SettingsButton.Get(), QuitButton.Get() })
	{
		UE::Evac::Widgets::ShowEntrance(Row, (Seconds - Delay) / GetPanelSeconds(), GetPanelFrom());
		Delay += EvacMainMenuScreenWidget::RowDelay;
	}
	Profile->SetRenderOpacity(FMath::Clamp(Seconds / ProfileSeconds, 0.f, 1.f));
}

void UEvacMainMenuScreenWidget::RefreshSound()
{
	const UEvacUserSettings* Settings = UEvacUserSettings::Get();
	const float Volume = IsValid(Settings) ? Settings->GetMasterVolume() : 1.f;
	SoundButton->SetIcon(Volume > 0.f ? SoundOnIcon : SoundOffIcon);
	if (UMaterialInstanceDynamic* Wave = SoundWave->GetDynamicMaterial())
	{
		const FVector2f Levels(EvacMainMenuScreenWidget::LowestWaveLevel, 1.f);
		const float Level = Volume > 0.f ? FMath::GetMappedRangeValueClamped(FVector2f(0.f, 1.f), Levels, Volume) : 0.f;
		Wave->SetScalarParameterValue(TEXT("Level"), Level);
	}
}

void UEvacMainMenuScreenWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// The field has no event for getting the focus, so check it every frame for the hints.
	const bool bEditing = NameBox->HasKeyboardFocus();
	if (bEditing != bEditingName)
	{
		bEditingName = bEditing;
		if (IsValid(GetHints()))
		{
			SetupHints();
		}
	}
	NameBox->SetRenderOpacity(bEditing ? 1.f : 0.f);
	UE::Evac::Widgets::ShowOrHide(NameText, !bEditing);
	if (!bEditing)
	{
		UE::Evac::Widgets::SetTextIfChanged(NameText, NameBox->GetText());
	}
	const bool bLit = bEditing || NameBox->IsHovered();
	ProfileEdit->SetColorAndOpacity(bLit ? PencilLitColor : PencilColor);
}

void UEvacMainMenuScreenWidget::FocusName()
{
	NameBox->SetKeyboardFocus();
}

UWidget* UEvacMainMenuScreenWidget::NativeGetDesiredFocusTarget() const
{
	return bOpenedOnMessage ? JoinButton : HostButton;
}

void UEvacMainMenuScreenWidget::OnMenuMessage()
{
	// With the join screen on top, that screen shows the message.
	UEvacSessionSubsystem* Sessions = UEvacSessionSubsystem::Get(this);
	if (!IsValid(Sessions) || !IsActivated() || !Sessions->HasMenuMessage())
	{
		return;
	}
	const FText Message = Sessions->TakeMenuMessage();
	MessageToast->ShowMessage(Message, EEvacMessageKind::Error);
	// The messages are about failed joins, and Join tries again.
	JoinButton->SetFocus();
}

void UEvacMainMenuScreenWidget::ShowSavedName()
{
	if (const UEvacUserSettings* Settings = UEvacUserSettings::Get())
	{
		NameBox->SetText(FText::FromString(Settings->GetPlayerName()));
	}
}

void UEvacMainMenuScreenWidget::OnNameCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get())
	{
		Settings->SetPlayerName(Text.ToString());
	}
	// The saved name may be shortened, or empty and shown as the default one.
	ShowSavedName();
	// Enter and Esc take the focus from the field. Without a focused button the keys would do nothing.
	if (CommitMethod == ETextCommit::OnEnter || CommitMethod == ETextCommit::OnCleared)
	{
		FocusLater();
	}
}

void UEvacMainMenuScreenWidget::OnJoinClicked()
{
	OpenJoinScreen();
}

void UEvacMainMenuScreenWidget::OpenJoinScreen()
{
	if (UEvacRootLayoutWidget* Layout = GetRootLayout())
	{
		Layout->Push<UEvacJoinScreenWidget>(UEvacUISettings::Resolve(GetDefault<UEvacUISettings>()->JoinScreen));
	}
}

void UEvacMainMenuScreenWidget::OnHostClicked()
{
	if (UEvacSessionSubsystem* Sessions = UEvacSessionSubsystem::Get(this))
	{
		Sessions->HostGame();
	}
}

void UEvacMainMenuScreenWidget::OnSettingsClicked()
{
	OpenSettingsScreen();
}

void UEvacMainMenuScreenWidget::OpenSettingsScreen()
{
	UEvacSettingsScreenWidget::Open(GetRootLayout());
}

bool UEvacMainMenuScreenWidget::NativeOnHandleBackAction()
{
	if (bEditingName)
	{
		// The field commits its text when it loses focus, so replace the canceled name first.
		ShowSavedName();
		FocusLater();
	}
	else
	{
		OnQuitClicked();
	}
	return true;
}

void UEvacMainMenuScreenWidget::OnQuitClicked()
{
	if (UEvacRootLayoutWidget* Layout = GetRootLayout())
	{
		bAskedToQuit = true;
		Layout->Push<UEvacQuitScreenWidget>(UEvacUISettings::Resolve(GetDefault<UEvacUISettings>()->QuitScreen));
	}
}

void UEvacMainMenuScreenWidget::OnIntroDone()
{
	Super::OnIntroDone();
	bAskedToQuit = false;
}

#if WITH_EDITOR
void UEvacMainMenuScreenWidget::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);
	UE::Evac::Widgets::WarnIfNotSet(CompileLog, SoundOnIcon, GET_MEMBER_NAME_CHECKED(ThisClass, SoundOnIcon));
	UE::Evac::Widgets::WarnIfNotSet(CompileLog, SoundOffIcon, GET_MEMBER_NAME_CHECKED(ThisClass, SoundOffIcon));
}
#endif

#undef LOCTEXT_NAMESPACE
