#include "Settings/EvacUserSettings.h"

#include "Engine/Engine.h"
#include "Evac.h"
#include "EvacUIText.h"
#include "HAL/IConsoleManager.h"
#include "Scalability.h"

namespace EvacUserSettings
{
	constexpr int32 MaxNameLength = 16;

	/** Values of r.AntiAliasingMethod. The game does not offer MSAA and uses TSR instead. */
	constexpr int32 MethodMSAA = 3;
	constexpr int32 MethodTSR = 4;

	/** By default overrides the project settings and device profiles, so the player's choice wins. */
	static void SetConsoleVariable(const TCHAR* Name, const int32 Value, const EConsoleVariableFlags Priority = ECVF_SetByGameOverride)
	{
		IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
		if (Variable == nullptr)
		{
			UE_LOG(LogEvac, Warning, TEXT("Settings: the engine has no console variable %s, %d not set"), Name, Value);
			return;
		}
		Variable->Set(Value, Priority);
	}
}

UEvacUserSettings* UEvacUserSettings::Get()
{
	if (!IsValid(GEngine))
	{
		return nullptr;
	}
	UEvacUserSettings* Settings = Cast<UEvacUserSettings>(GEngine->GetGameUserSettings());
	ensureMsgf(IsValid(Settings), TEXT("Settings: GameUserSettingsClassName in DefaultEngine.ini does not name UEvacUserSettings"));
	return Settings;
}

void UEvacUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	PlayerName.Empty();
	MouseSensitivity = 1.f;
	MasterVolume = 1.f;
	bMuted = false;
	AntiAliasing = EvacUserSettings::MethodTSR;
	bMotionBlur = true;
	bLargeHUD = false;
	GamepadLabels = EEvacGamepadLabels::Xbox;
}

void UEvacUserSettings::LoadSettings(const bool bForceReload /*= false*/)
{
	Super::LoadSettings(bForceReload);
	// The file can be edited by hand.
	MouseSensitivity = FMath::Clamp(MouseSensitivity, MinMouseSensitivity, MaxMouseSensitivity);
	MasterVolume = FMath::Clamp(MasterVolume, 0.f, 1.f);
	const bool bOffered = AntiAliasing != EvacUserSettings::MethodMSAA;
	AntiAliasing = bOffered ? FMath::Clamp(AntiAliasing, 0, EvacUserSettings::MethodTSR) : EvacUserSettings::MethodTSR;
	if (RaiseLighting())
	{
		// During engine startup ApplyNonResolutionSettings leaves the quality levels as they are in the file.
		Scalability::SetQualityLevels(ScalabilityQuality);
	}
}

void UEvacUserSettings::ApplyNonResolutionSettings()
{
	Super::ApplyNonResolutionSettings();
	ApplyOwn();
}

void UEvacUserSettings::SetOverallScalabilityLevel(const int32 Value)
{
	// The engine picks a render scale to go with the level. Here the scale is an option of its own.
	const float RenderScale = ScalabilityQuality.ResolutionQuality;
	Super::SetOverallScalabilityLevel(Value);
	ScalabilityQuality.ResolutionQuality = RenderScale;
	RaiseLighting();
}

void UEvacUserSettings::ConfirmVideoMode()
{
	if (bVideoOnTrial)
	{
		// The engine takes over and confirms the size of any window that has just been resized. This one is on trial.
		RevertVideoMode();
		return;
	}
	Super::ConfirmVideoMode();
}

void UEvacUserSettings::TryVideoMode(const EWindowMode::Type Mode, const FIntPoint& Resolution)
{
	// An undo returns to the confirmed mode, so that has to be the one in use now.
	ConfirmVideoMode();
	bVideoOnTrial = true;
	TrialMode = Mode;
	TrialResolution = Resolution;
	RequestResolutionChange(Resolution.X, Resolution.Y, Mode, /*bInDoOverrides=*/false, GetClosestMonitorIndex());
}

void UEvacUserSettings::KeepVideoMode()
{
	if (!bVideoOnTrial)
	{
		return;
	}
	bVideoOnTrial = false;
	SetFullscreenMode(TrialMode);
	SetScreenResolution(TrialResolution);
	ConfirmVideoMode();
	ApplyResolutionSettings(/*bCheckForCommandLineOverrides=*/false);
}

void UEvacUserSettings::UndoVideoMode()
{
	if (!bVideoOnTrial)
	{
		return;
	}
	bVideoOnTrial = false;
	RevertVideoMode();
	ApplyResolutionSettings(/*bCheckForCommandLineOverrides=*/false);
}

bool UEvacUserSettings::RaiseLighting()
{
	const bool bTooLow = GetGlobalIlluminationQuality() < LowestLighting;
	if (bTooLow)
	{
		SetGlobalIlluminationQuality(LowestLighting);
	}
	return bTooLow;
}

void UEvacUserSettings::ApplyOwn() const
{
	EvacUserSettings::SetConsoleVariable(TEXT("r.AntiAliasingMethod"), AntiAliasing);
	// -1 leaves the amount to the map's post process.
	EvacUserSettings::SetConsoleVariable(TEXT("r.MotionBlur.Amount"), bMotionBlur ? -1 : 0);
	if (ScalabilityQuality.ResolutionQuality <= 0.f)
	{
		// The engine applies only a scale above 0, so the one chosen before "Auto" would stay. A higher priority than the engine's
		// own would block its later changes.
		EvacUserSettings::SetConsoleVariable(TEXT("r.ScreenPercentage"), 0, ECVF_SetByScalability);
	}
}

void UEvacUserSettings::KeepChange()
{
	SaveSettings();
	OnSettingChanged.Broadcast();
}

FString UEvacUserSettings::GetPlayerName() const
{
	return PlayerName.IsEmpty() ? GetDefaultPlayerName() : PlayerName;
}

FString UEvacUserSettings::GetDefaultPlayerName()
{
	return UE_EVAC_UI_TEXT("Menu.DefaultName").ToString();
}

FString UEvacUserSettings::CleanPlayerName(const FString& Name)
{
	// The name is sent as a URL option, so characters that separate options would cut it short.
	const FString Clean = Name.Replace(TEXT("?"), TEXT("")).Replace(TEXT("="), TEXT("")).Replace(TEXT("#"), TEXT(""));
	return Clean.TrimStartAndEnd().Left(EvacUserSettings::MaxNameLength).TrimEnd();
}

void UEvacUserSettings::SetPlayerName(const FString& Name)
{
	FString Kept = CleanPlayerName(Name);
	if (Kept.Equals(GetDefaultPlayerName()))
	{
		// Stored as empty, so that the default name follows the language.
		Kept.Empty();
	}
	if (Kept.Equals(PlayerName))
	{
		return;
	}
	PlayerName = Kept;
	KeepChange();
}

void UEvacUserSettings::SetMouseSensitivity(const float Value)
{
	const float Kept = FMath::Clamp(Value, MinMouseSensitivity, MaxMouseSensitivity);
	if (FMath::IsNearlyEqual(Kept, MouseSensitivity))
	{
		return;
	}
	MouseSensitivity = Kept;
	OnSettingChanged.Broadcast();
}

void UEvacUserSettings::SetMasterVolume(const float Value)
{
	const float Kept = FMath::Clamp(Value, 0.f, 1.f);
	if (FMath::IsNearlyEqual(Kept, GetMasterVolume()))
	{
		return;
	}
	MasterVolume = Kept;
	bMuted = false;
	OnSettingChanged.Broadcast();
}

void UEvacUserSettings::SetMuted(const bool bInMuted)
{
	bMuted = bInMuted;
	if (!bMuted && MasterVolume <= 0.f)
	{
		constexpr float HalfVolume = 0.5f;
		MasterVolume = HalfVolume;
	}
	OnSettingChanged.Broadcast();
}

void UEvacUserSettings::SetAntiAliasing(const int32 Method)
{
	AntiAliasing = Method;
	ApplyOwn();
	KeepChange();
}

void UEvacUserSettings::SetMotionBlur(const bool bOn)
{
	bMotionBlur = bOn;
	ApplyOwn();
	KeepChange();
}

void UEvacUserSettings::SetHUDLarge(const bool bLarge)
{
	bLargeHUD = bLarge;
	KeepChange();
}

void UEvacUserSettings::SetGamepadLabels(const EEvacGamepadLabels Labels)
{
	GamepadLabels = Labels;
	KeepChange();
}
