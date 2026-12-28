#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "EvacButtonWidget.generated.h"

class UImage;
class UTextBlock;
class UTexture2D;
class UWidget;

/**
 * Base class of the menu buttons. The widget blueprint supplies a Background image and a Label, and this class colors them by
 * state. The focus has its own look that wins over the hover, because CommonUI's hovered style follows only the mouse.
 */
UCLASS()
class UEvacButtonWidget : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	void SetLabel(const FText& InLabel);

	/** Null hides the icon. */
	void SetIcon(UTexture2D* Texture);

	/** Shows or hides the thin line below a menu row. The last row has none. */
	void SetRowLine(const bool bShow);

	/** Call when the screen has started or stopped showing the focus. */
	void RefreshLook()
	{
		UpdateLook();
	}

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnHovered() override;
	virtual void NativeOnUnhovered() override;
	virtual void NativeOnClicked() override;
	virtual void NativeOnPressed() override;
	virtual void NativeOnReleased() override;
	virtual void NativeOnEnabled() override;
	virtual void NativeOnDisabled() override;
	virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;

	/** Called after the plate and the label get a new look, so a child class can tint its own parts. */
	virtual void OnLookChanged(const bool bShowFocus)
	{
	}

	/** Returns whether the mouse is over the button. A click then came from the mouse and not from a key. */
	bool IsMouseOver() const
	{
		return bMouseOver;
	}

	/** Sets the label's opacity, 0 to 1, separately from its color. */
	void SetLabelOpacity(const float Opacity);

	/** Replaces the plate's state color with one that says more than the state does. Unset restores the state's color. */
	void SetOwnPlate(const TOptional<FLinearColor>& InPlate)
	{
		OwnPlate = InPlate;
	}
	bool HasOwnPlate() const
	{
		return OwnPlate.IsSet();
	}

	const FLinearColor& GetInkColor(const bool bShowFocus) const
	{
		return bShowFocus ? TextOnSignalColor : TextColor;
	}

private:
	/** The look of a state: the plate, the text on it, and the light over the plate (0 to 1). */
	struct FLook
	{
		FLinearColor Plate;
		FLinearColor Text;
		float Light = 0.f;
	};

	/** Updates everything that shows the state. The colors fade over LookFadeTime. */
	void UpdateLook();

	FLook ChooseLook(const bool bFocusSeen) const;

	/** Starts fading to a look, or shows it right away if it is the first one or there is no fade. */
	void StartFade(const FLook& Look);

	/** Plays the hover sound once per visit, whether by the mouse or by the focus. */
	void PlayHoverOnce();

	void ShowColors(const FLinearColor& Plate, const FLinearColor& Text, const float Light);

	/** Returns whether the button is focused and the screen shows the focus. */
	bool IsFocusSeen() const;

	/** Positions the parts of a menu row as they are this long after it got the focus, s. 0 is the row at rest. */
	void ShowRow(const float Seconds);

	/** The plate behind the text, tinted by state. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Background;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Label;

	/** See SetOwnPlate. */
	TOptional<FLinearColor> OwnPlate;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor IdleColor = FLinearColor(1.f, 1.f, 1.f, 0.07f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor HoverColor = FLinearColor(1.f, 1.f, 1.f, 0.14f);

	/** Text colors at rest and on the orange plate. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor TextColor = FLinearColor(0.879f, 0.855f, 0.807f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor TextOnSignalColor = FLinearColor(0.0070f, 0.0080f, 0.0097f, 1.f);

	/** How long a state change takes to recolor the plate and the text, s. 0 is instant. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look", meta = (ClampMin = "0.0", Units = "s"))
	float LookFadeTime = 0.08f;

	/** The light over an orange plate. The plate is a picture with a gradient, and a tint can only darken it. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> Lift;

	/** The grain over the plate, with the plate's opacity. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> Grain;

	/** The line below a menu row, visible while the row is not the selected one. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> RowLine;

	/** Shown only in focus: the orange strip of a row, the orange outline of a card. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> FocusMark;

	/** The icon before the text, in the text color. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> Icon;

	/** Slides in at the end of a focused row, in the text color. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> Chevron;

	/** The texture Icon shows until a screen sets another with SetIcon. */
	UPROPERTY(EditAnywhere, Category = "Evac|Look")
	TObjectPtr<UTexture2D> IconTexture;

	/**
	 * The button is a menu row: its plate grows from the left as it gets the focus, and hovering takes the focus, so the mouse,
	 * the keys and the gamepad share one selected row.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	bool bMenuRow = false;

	bool bRowLine = true;

	/** Hovering takes the focus, as with a menu row, but without the row's motion. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	bool bFocusOnHover = false;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor FocusColor = FLinearColor(1.f, 0.147f, 0.0103f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor PressedColor = FLinearColor(0.584f, 0.0766f, 0.0044f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor DisabledColor = FLinearColor(1.f, 1.f, 1.f, 0.04f);

	/** Text color under the mouse. With an alpha of 0 it stays as at rest. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor TextHoverColor = FLinearColor::Transparent;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor TextDisabledColor = FLinearColor(0.0908f, 0.0976f, 0.1095f, 1.f);

	bool bMouseOver = false;
	bool bFocused = false;
	bool bHeld = false;
	bool bHoverSoundPlayed = false;

	/** The look on screen, the one the fade started from and the one it goes to. */
	FLinearColor ShownPlate = FLinearColor::Transparent;
	FLinearColor ShownText = FLinearColor::White;
	FLinearColor FromPlate = FLinearColor::Transparent;
	FLinearColor FromText = FLinearColor::White;
	FLinearColor ToPlate = FLinearColor::Transparent;
	FLinearColor ToText = FLinearColor::White;
	float ShownLight = 0.f;
	float FromLight = 0.f;
	float ToLight = 0.f;

	/** Whether any look has been shown yet. The first one is set right away. */
	bool bLookShown = false;

	/** Time into the color fade, s. Negative when it is not running. */
	float LookTime = -1.f;

	/** Time since a menu row got the focus, s. Negative while it has no focus. */
	float RowTime = -1.f;
};
