#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "EvacScreenWidget.generated.h"

class UEvacHintButtonWidget;
class UEvacInputHintsWidget;
class UEvacRootLayoutWidget;
class UGameViewportClient;
class UImage;
class UWidget;
enum class EEvacHintKey : uint8;

/** Base class of the menu screens. The child widgets come from the widget blueprint. */
UCLASS(Abstract)
class UEvacScreenWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	UEvacScreenWidget();

	/** Fades the screen out, then deactivates it. Calls during the fade do nothing. */
	void Close();

	bool IsClosing() const
	{
		return OutroTime >= 0.f;
	}

	/**
	 * Returns whether the focused button should look focused. The keys work from the moment a screen opens, but the highlight
	 * appears only with the first key press. With a gamepad it always shows, because no cursor tells the player where they are.
	 */
	bool ShouldShowFocus() const;

	/** Tells the screen that a button got the focus from the mouse. The highlight then waits for the next key press. */
	void NoteMouse()
	{
		bKeysInUse = false;
	}

	/** Stores the button that took the focus, so a click on the empty background can give it back. */
	void RememberFocus(UWidget* Widget)
	{
		LastFocused = Widget;
	}

	/** Sets the layout this screen is on. The next screens open there. */
	void SetRoot(UEvacRootLayoutWidget* InRoot);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

	/** A click on the background focuses the screen itself, which passes the focus on to the last focused button. */
	virtual FReply NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent) override;

	/** Fills the hint row. Called only if the screen has one. */
	virtual void SetupHints()
	{
	}

	/** Closes the screen. The keys come from the back action in the CommonInput settings (IA_UIBack). */
	virtual bool NativeOnHandleBackAction() override;

	/** Returns the button to focus after a click on the background if none has had the focus yet. Never a text field. */
	virtual UWidget* GetFocusAfterClickAway() const;

	/** Returns the menu scene's camera for this screen. None over the game. */
	virtual FName GetSceneCamera() const
	{
		return NAME_None;
	}

	/** Returns the picture behind the screen: Scene, unless the screen has one under another name. Null if there is none. */
	virtual UWidget* GetScenePicture() const
	{
		return Scene;
	}

	/** Returns whether the screen's picture covers the world, which is then not rendered. */
	virtual bool ShouldHideWorld() const
	{
		return bHidesWorld;
	}

	/** Returns how much of the screen is there at this fraction (0 to 1) of its intro. */
	virtual float EaseIntro(const float Share) const
	{
		return 1.f - FMath::Square(1.f - Share);
	}

	/** Positions the parts of the screen as they are this long after it opened, s. */
	virtual void ShowIntro(const float Seconds);

	/** Returns how long the screen and its parts take to come in, s. */
	virtual float GetIntroLength() const;

	/** Returns the time in the intro to start from, s. */
	virtual float GetIntroStart() const
	{
		return 0.f;
	}

	virtual void OnIntroDone()
	{
	}

	/** Returns whether the picture appears through smoke. If not, the whole screen comes out of black. */
	virtual bool ShouldOpenThroughSmoke() const
	{
		return true;
	}

	/** Returns whether the previous screen showed the same picture, so it does not fade in again. */
	virtual bool ShouldKeepPicture() const
	{
		return false;
	}

	/**
	 * Focuses a widget on the next frame, or the last focused button if Target is null. Delayed because a text field committed
	 * with Enter clears the keyboard focus right after its commit event.
	 */
	void FocusLater(UWidget* Target = nullptr);

	/** Sets how long the screen takes to come in, s, and how far to the left it starts. For constructors. */
	void SetIntro(const float Seconds, const float Shift);

	/** Makes the screen a small panel that rises over a picture, with a narrower title. For constructors. */
	void SetUpAsDialog();

	/** Adds a hint that only reminds of a key. Returns null if the screen has no hint row. */
	UEvacHintButtonWidget* AddHint(const EEvacHintKey Key, const FText& Text);

	/** Adds the back key hint. It can be clicked too, so the mouse can leave a screen without a back button. */
	void AddBackHint(const FText& Text);

	/** Returns the hint row at the bottom, or null. */
	UEvacInputHintsWidget* GetHints() const
	{
		return Hints;
	}

	/** Returns the layout this screen is on, or null once it is gone. */
	UEvacRootLayoutWidget* GetRootLayout() const;

	float GetPanelSeconds() const
	{
		return PanelSeconds;
	}

	/** Offset from the panel's final position. */
	const FVector2D& GetPanelFrom() const
	{
		return PanelFrom;
	}

private:
	/** Returns the last focused button, or GetFocusAfterClickAway if it cannot take the focus. */
	UWidget* GetButtonToRefocus() const;

	/** Returns whether the whole screen is there from its first frame and only its parts move. */
	bool IsWholeAtOnce() const;

	/** Returns whether the screen has parts that come in separately. A screen without them moves in as a whole. */
	bool HasMovingParts() const;

	/** Returns the picture's image with the material M_UI_Scene. It is named like the picture, plus "Image". */
	UImage* GetSceneImage() const;

	/** Returns the viewport of this screen's game, or null without a world. */
	UGameViewportClient* GetGameView() const;

	/** Fits the title to TitleWidth again when its text has changed (FEvacTitleFit). */
	void FitTitle();

	// Steps of NativeTick, in call order.

	/** Turns world rendering off under a picture that covers the world, and back on as the screen fades out. */
	void UpdateWorldRendering();

	void MoveScene(const FGeometry& MyGeometry, const float DeltaTime);

	/** Carries out the request from FocusLater. */
	void GiveWaitingFocus();

	/** Advances the outro and deactivates the screen when it ends. */
	void AdvanceOutro(const float DeltaTime);

	void AdvanceIntro(const float DeltaTime);

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UEvacInputHintsWidget> Hints;

	TWeakObjectPtr<UEvacRootLayoutWidget> Root;

	/** The screen has a picture that covers the world, so the world is not rendered. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	bool bHidesWorld = false;

	/** Intro length, s, and how far to the left the screen starts. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look", meta = (ClampMin = "0.01", Units = "s"))
	float IntroSeconds = 0.2f;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	float IntroShift = 16.f;

	/** Max width of the title (TitleText). A wider Russian one is set smaller and tighter. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look", meta = (ClampMin = "0"))
	float TitleWidth = 800.f;

	/** Length of the panel's intro, s, and the offset it slides in from. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look", meta = (ClampMin = "0.01", Units = "s"))
	float PanelSeconds = 0.46f;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FVector2D PanelFrom = FVector2D(-38.4, 0.0);

	// Parts that come in separately: the picture appears, the panel slides in, the bottom row rises.

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Scene;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Panel;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Foot;

	/** The words the title was last fitted to. A string and not the FText, because a language change gives the same FText other words. */
	FString TitleFitted;

	/** The title's font in the widget blueprint. */
	FSlateFontInfo TitleFont;

	FVector2D SceneShift = FVector2D::ZeroVector;

	/** The player is navigating with the keys, see ShouldShowFocus. */
	bool bKeysInUse = false;

	TWeakObjectPtr<UWidget> LastFocused;

	/** The target of FocusLater, and whether the request is still pending. */
	TWeakObjectPtr<UWidget> FocusNext;
	bool bFocusNext = false;

	/** Time into the intro, s. Negative when it is not running. */
	float IntroTime = -1.f;

	/** Time into the outro, s. Negative when it is not running. */
	float OutroTime = -1.f;
};
