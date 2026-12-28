#pragma once

#include "CoreMinimal.h"
#include "Settings/EvacOptions.h"
#include "UI/Common/EvacScreenWidget.h"
#include "EvacSettingsScreenWidget.generated.h"

class UEvacButtonWidget;
class UEvacRootLayoutWidget;
class UEvacSettingRowWidget;
class UWidget;

/**
 * The settings screen. Changes apply right away, except the window mode and the resolution, which wait for Apply because the
 * screen blinks when they change. The same screen opens from the main menu and from the pause menu over the game.
 */
UCLASS()
class UEvacSettingsScreenWidget : public UEvacScreenWidget
{
	GENERATED_BODY()

public:
	/** Opens the settings on top of the other menus. Does nothing without a layout. */
	static void Open(UEvacRootLayoutWidget* Layout);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;
	virtual void SetupHints() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

	virtual FName GetSceneCamera() const override
	{
		return TEXT("CAM_Settings");
	}

	virtual bool ShouldHideWorld() const override
	{
		return Super::ShouldHideWorld() && !IsInGame();
	}
	virtual UWidget* GetScenePicture() const override
	{
		return IsInGame() ? nullptr : MenuPlate.Get();
	}

private:
	/** An option of FEvacOptions and the widget that shows it. */
	struct FOptionRow
	{
		EEvacOption Option = EEvacOption::Count;

		/** The row in the widget blueprint, named after the option: "QualityRow", "ShadowsRow". */
		TWeakObjectPtr<UEvacSettingRowWidget> Row;
	};

	bool IsInGame() const;

	void ReadVideo();

	void BindSliders();
	void BindChoices();
	void BindButtons();

	/** Writes all the values into the widgets. */
	void RefreshTexts();

	void RefreshSliders();
	void RefreshVideo();
	void RefreshOptions();

	void ChangeSensitivity(const float Change);

	/** Full volume is 1. */
	void ChangeVolume(const float Change);

	void OnSensitivityPicked(const float Fraction);
	void OnVolumePicked(const float Fraction);

	/** Writes the settings file. Moving a slider changes only the value. */
	void OnSliderReleased() const;

	/** Wraps around. The window changes only on Apply. */
	void OnWindowModeStep(const int32 Step);

	/** Wraps around. The resolution changes only on Apply. */
	void OnResolutionStep(const int32 Step);

	/** Step is 1 or -1. The option changes right away. */
	void StepOption(const EEvacOption Option, const int32 Step);

	/** Applies the selection, or keeps it if it has been applied and waits for the player's word. */
	void OnApplyVideoClicked();

	void ApplyVideo();
	void KeepVideo();

	/** Goes back to the mode in use before Apply: a mode that the monitor cannot show leaves nothing to click on. */
	void RevertVideo();

	bool IsVideoOnTrial() const
	{
		return VideoTrialEnd > 0.0;
	}

	void RefreshApplyButton();

	/** The button is about to be disabled and must not keep the focus. */
	void MoveFocusOffApply();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacSettingRowWidget> SensitivityRow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacSettingRowWidget> VolumeRow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacSettingRowWidget> WindowRow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacSettingRowWidget> ResolutionRow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> ApplyButton;

	/** Goes back, same as Esc. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> DoneButton;

	/** Blur and darkening over the game, visible only there. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> GameBackdrop;

	/** The picture behind the screen when it is opened from the main menu. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> MenuPlate;

	TArray<FOptionRow> OptionRows;

	/** Available resolutions, small to large, the selected one, and the selected window mode (EWindowMode). */
	TArray<FIntPoint> Resolutions;
	int32 ResolutionIndex = 0;
	int32 WindowMode = 0;

	/** What is in use now. Apply waits for a different selection. */
	int32 AppliedResolutionIndex = 0;
	int32 AppliedWindowMode = 0;

	/** Real time at which an applied mode that the player has not kept is undone, s. 0: nothing waits. */
	double VideoTrialEnd = 0.0;
};
