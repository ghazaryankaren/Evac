#pragma once

#include "CoreMinimal.h"
#include "UI/Common/EvacButtonWidget.h"
#include "EvacSettingRowWidget.generated.h"

class UImage;
class UTextBlock;
class UWidget;

/** A step of the value: -1 back, 1 forward. */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnRowStepDelegate, int32);

/** A position picked on the slider, 0 to 1 along its track. */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnRowPickDelegate, float);

/**
 * A settings row with a slider or a choice between two arrows. It only reports what the player does; the screen changes the
 * setting and writes the new value back.
 */
UCLASS()
class UEvacSettingRowWidget : public UEvacButtonWidget
{
	GENERATED_BODY()

public:
	/** Fraction is the filled part of the track, 0 to 1. */
	void SetSlider(const float Fraction, const FText& Value);

	/** bOff means the feature is switched off, and its value is not highlighted. */
	void SetChoice(const FText& Value, const bool bOff = false);

	/**
	 * Returns the slider position, 0 to 1, for a press at X from the track's left edge, or nothing if it is more than Slack past
	 * the track's ends. The handle's center lands under the cursor, so it stops half its width short of both ends.
	 */
	static TOptional<float> GetTrackFraction(const float X, const float TrackWidth, const float HandleWidth, const float Slack);

	FOnRowStepDelegate OnStep;
	FOnRowPickDelegate OnPick;

protected:
	virtual FNavigationReply NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent,
		const FNavigationReply& InDefaultReply) override;
	virtual void NativeOnPressed() override;
	virtual void NativeOnReleased() override;
	virtual void NativeOnClicked() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;
	virtual void OnLookChanged(const bool bShowFocus) override;

private:
	/** Returns the slider position under the mouse, or nothing if it is more than Slack past the track's ends. */
	TOptional<float> GetFractionUnderCursor(const float Slack) const;

	/** How far past the track's ends a press still counts. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look", meta = (ClampMin = "0.0"))
	float TrackSlack = 6.f;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ValueText;

	/** The slider: a horizontal box with the filled part, the handle and the rest. Absent in a row with a choice. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Track;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> FillPart;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> RestPart;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> Handle;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> ChevLeft;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> ChevRight;

	/** Colors of the fill and the handle at rest, the arrows at rest, and all of them in focus. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor AccentColor = FLinearColor(0.879f, 0.855f, 0.807f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor ArrowColor = FLinearColor(0.324f, 0.305f, 0.275f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor AccentFocusColor = FLinearColor(1.f, 0.147f, 0.0103f, 1.f);

	/** Color of a choice's value, and of the value when the feature is switched off. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor ValueColor = FLinearColor(1.f, 0.165f, 0.0513f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor ValueOffColor = FLinearColor(0.879f, 0.855f, 0.807f, 1.f);

	/** Show the arrows only under the mouse and in focus. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	bool bArrowsOnDemand = false;

	/** The press came from the left mouse button, not from a key or the gamepad's A. */
	bool bPressedByMouse = false;

	/** The left mouse button was pressed on the track, so the handle follows the cursor until it is released. */
	bool bDragging = false;

	/** The last position reported by OnPick. Negative if none since the press. */
	float LastPick = -1.f;
};
