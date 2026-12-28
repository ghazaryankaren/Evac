#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "EvacUserSettings.generated.h"

/**
 * Whose names the gamepad's buttons have on the screen. The player chooses, because the game cannot tell: programs like DS4Windows
 * present a PlayStation gamepad as an Xbox one.
 */
UENUM()
enum class EEvacGamepadLabels : uint8
{
	Xbox,
	PlayStation
};

/**
 * What the player sets in the menus: the engine's own settings and the game's. Every change is saved right away, with two
 * exceptions. The mouse sensitivity and the sound wait for SaveSettings, because a slider changes them many times a second. A window
 * mode is first shown on trial, see TryVideoMode.
 */
UCLASS()
class UEvacUserSettings final : public UGameUserSettings
{
	GENERATED_BODY()

public:
	/** Null if the config sets another user settings class. */
	static UEvacUserSettings* Get();

	virtual void SetToDefaults() override;
	virtual void LoadSettings(const bool bForceReload = false) override;
	virtual void ApplyNonResolutionSettings() override;
	virtual void SetOverallScalabilityLevel(const int32 Value) override;
	virtual void ConfirmVideoMode() override;

	/**
	 * Shows the window mode on trial, until KeepVideoMode or UndoVideoMode. Meanwhile the settings hold the mode in use before it:
	 * the engine writes them to the file whenever the window moves, and the next launch must not start in a mode that the monitor
	 * may not show.
	 */
	void TryVideoMode(const EWindowMode::Type Mode, const FIntPoint& Resolution);

	/** Not saved until SaveSettings. */
	void KeepVideoMode();
	void UndoVideoMode();

	/** The name typed in the main menu, or GetDefaultPlayerName if the player left the field empty. */
	FString GetPlayerName() const;
	void SetPlayerName(const FString& Name);
	static FString GetDefaultPlayerName();

	/** Returns the name as the other player will see it: trimmed, shortened and without the characters that separate URL options. */
	static FString CleanPlayerName(const FString& Name);

	float GetMouseSensitivity() const
	{
		return MouseSensitivity;
	}
	void SetMouseSensitivity(const float Value);

	/** 0 to 1. 0 while the sound is muted. */
	float GetMasterVolume() const
	{
		return bMuted ? 0.f : MasterVolume;
	}

	/** Also unmutes the sound if Value differs from the volume heard now. */
	void SetMasterVolume(const float Value);

	/** Muting keeps the volume, and unmuting restores it. If it was 0, unmuting sets it to half. */
	void SetMuted(const bool bInMuted);

	/** Value of r.AntiAliasingMethod. */
	int32 GetAntiAliasing() const
	{
		return AntiAliasing;
	}
	void SetAntiAliasing(const int32 Method);

	bool IsMotionBlurOn() const
	{
		return bMotionBlur;
	}
	void SetMotionBlur(const bool bOn);

	bool IsHUDLarge() const
	{
		return bLargeHUD;
	}
	void SetHUDLarge(const bool bLarge);

	/** Scale of the HUD blocks and the prompts, relative to their assets. */
	float GetHUDScale() const
	{
		constexpr float LargeScale = 1.15f;
		return bLargeHUD ? LargeScale : 1.f;
	}

	EEvacGamepadLabels GetGamepadLabels() const
	{
		return GamepadLabels;
	}
	void SetGamepadLabels(const EEvacGamepadLabels Labels);

	/** Fires when one of the game's own settings changes, but not for the engine's. */
	FSimpleMulticastDelegate OnSettingChanged;

	static constexpr float MinMouseSensitivity = 0.1f;
	static constexpr float MaxMouseSensitivity = 5.f;

	/**
	 * The engine's medium. At low the engine turns Lumen off, and the maps, lit only by movable lights, look flat and washed out.
	 * Neither the overall quality nor a settings file can take the lighting below this.
	 */
	static constexpr int32 LowestLighting = 1;

private:
	/** Returns whether the lighting was below LowestLighting. */
	bool RaiseLighting();

	/** Sets the console variables for the settings that the engine does not store. */
	void ApplyOwn() const;

	void KeepChange();

	/** Valid only while bVideoOnTrial is true. */
	EWindowMode::Type TrialMode = EWindowMode::Windowed;
	FIntPoint TrialResolution = FIntPoint::ZeroValue;

	bool bVideoOnTrial = false;

	UPROPERTY(Config)
	FString PlayerName;

	UPROPERTY(Config)
	float MouseSensitivity = 1.f;

	UPROPERTY(Config)
	float MasterVolume = 1.f;

	UPROPERTY(Config)
	bool bMuted = false;

	/** 4 is TSR, the engine's own default. */
	UPROPERTY(Config)
	int32 AntiAliasing = 4;

	UPROPERTY(Config)
	bool bMotionBlur = true;

	UPROPERTY(Config)
	bool bLargeHUD = false;

	UPROPERTY(Config)
	EEvacGamepadLabels GamepadLabels = EEvacGamepadLabels::Xbox;
};
