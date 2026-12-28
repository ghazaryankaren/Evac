#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EvacDownOverlayWidget.generated.h"

class UEvacVitalsViewModel;
class UImage;
class UTextBlock;
class UWidget;

/**
 * Shows the player's own condition: a red edge while health is low, a red screen and a message while down. The HUD uses it twice,
 * with different widget blueprints: the red below its other blocks and the message above them.
 */
UCLASS()
class UEvacDownOverlayWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/**
	 * @param InViewModel Null keeps the last look.
	 * @param InLowHealth At or below this health the edge of the screen turns red.
	 */
	void SetViewModel(UEvacVitalsViewModel* InViewModel, const int32 InLowHealth);

protected:
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;

private:
	void Unbind();
	void Refresh();

	/** Fades the red edge in while health is low, and out again. The material does the pulsing. */
	void AdvanceHurt(const float DeltaTime);

	void AdvanceFall(const float DeltaTime);

	/** The red edge that pulses while health is low. An image with the material M_UI_Hurt. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> HurtVignette;

	/** The red over the whole screen while down. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> DownVignette;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> DownBox;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DownHintText;

	/** What a downed player reads: while waiting for the teammate, and while being revived. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FText DownHint = NSLOCTEXT("EvacHUD", "DownHint", "Wait for your teammate");

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FText BeingLiftedHint = NSLOCTEXT("EvacHUD", "BeingLiftedHint", "Your teammate is lifting you");

	UPROPERTY(Transient)
	TObjectPtr<UEvacVitalsViewModel> ViewModel;

	int32 LowHealth = 0;

	/** Current strength of the red edge, 0 to 1. */
	float HurtShare = 0.f;

	/** Time since the player went down, s, used to fade in the red. Negative while they are up. */
	float DownTime = -1.f;
};
