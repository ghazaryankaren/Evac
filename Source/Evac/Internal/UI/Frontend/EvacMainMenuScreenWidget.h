#pragma once

#include "CoreMinimal.h"
#include "UI/Common/EvacScreenWidget.h"
#include "EvacMainMenuScreenWidget.generated.h"

class UEditableTextBox;
class UEvacButtonWidget;
class UEvacToastWidget;
class UImage;
class UTextBlock;
class UTexture2D;
class UWidget;

/** The main menu. UEvacSessionSubsystem runs the sessions, and UEvacUserSettings stores the player's name and the volume. */
UCLASS(MinimalAPI)
class UEvacMainMenuScreenWidget : public UEvacScreenWidget
{
	GENERATED_BODY()

public:
	/** Puts the keyboard focus in the player name field. For the debug command EvacFocusName. */
	EVAC_API void FocusName();

	EVAC_API void OpenJoinScreen();
	EVAC_API void OpenSettingsScreen();

#if WITH_EDITOR
	/** Warns about missing pictures. */
	virtual void ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	virtual void NativeOnInitialized() override;
	virtual void SetupHints() override;
	virtual void NativeOnActivated() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual FName GetSceneCamera() const override
	{
		return TEXT("CAM_Main");
	}

	/** Ends editing the name without saving it, or asks whether to quit. */
	virtual bool NativeOnHandleBackAction() override;
	virtual void ShowIntro(const float Seconds) override;
	virtual float GetIntroLength() const override
	{
		return FMath::Max(Super::GetIntroLength(), ProfileSeconds);
	}
	virtual bool ShouldKeepPicture() const override
	{
		return bAskedToQuit;
	}
	virtual float GetIntroStart() const override
	{
		return bAskedToQuit ? GetIntroLength() : 0.f;
	}
	virtual void OnIntroDone() override;

private:
	void BindButtons();

	void OnHostClicked();
	void OnJoinClicked();
	void OnSettingsClicked();

	/** Asks whether to quit. */
	void OnQuitClicked();

	/** Mutes the game or restores the previous volume. */
	void OnSoundClicked();

	void RefreshSound();

	/** Shows the session subsystem's message if this screen is on top, and moves the focus to Join. */
	void OnMenuMessage();

	/** Puts the saved name, or the default one, into the field. */
	void ShowSavedName();

	/**
	 * Saves the typed name; an empty one becomes the default. Called on Enter, when the field loses focus, and on Esc with the name
	 * from before the edit.
	 */
	UFUNCTION()
	void OnNameCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	/** Clips the logo. It widens from the left as the menu opens. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> LogoClip;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Logo;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Profile;

	/** The pencil on the name plate, lit under the mouse and while the name is being edited. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> ProfileEdit;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor PencilColor = FLinearColor(0.665f, 0.665f, 0.644f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor PencilLitColor = FLinearColor(1.f, 0.165f, 0.0513f, 1.f);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEditableTextBox> NameBox;

	/** The name in the design's capitals, visible while it is not being edited. The name itself stays as typed. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;

	/** Briefly shows at the top that the sound was turned off or on. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacToastWidget> NoticeToast;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> HostButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> JoinButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> SettingsButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> QuitButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacToastWidget> MessageToast;

	/** The speaker button at the bottom right. The M key does the same. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> SoundButton;

	/** The wave next to the speaker. Its material's Level follows the volume. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> SoundWave;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	TObjectPtr<UTexture2D> SoundOnIcon;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	TObjectPtr<UTexture2D> SoundOffIcon;

	/** The menu opened with a message, which is about a failed join, so the focus starts on Join. */
	bool bOpenedOnMessage = false;

	/** The name is being edited, so the hints say Confirm and Cancel instead of Select. */
	bool bEditingName = false;

	/** "Quit game?" is open over the menu. When it closes, the menu is there right away and does not come in again. */
	bool bAskedToQuit = false;

	/** Size of LogoClip in the widget blueprint. */
	FVector2D LogoSize = FVector2D::ZeroVector;

	/** Fade-in time of the player's name plate, s. */
	static constexpr float ProfileSeconds = 1.f;
};
