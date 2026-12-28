#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EvacVitalsWidget.generated.h"

class UImage;
class UTextBlock;
class UEvacVitalsViewModel;

/**
 * A survivor's portrait, name and health on the HUD. A widget of its own because it animates: the bar runs to its new length, and
 * low health turns red and pulses.
 */
UCLASS()
class UEvacVitalsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Health at or below InLowHealth counts as low. A null model keeps the last look. */
	void SetViewModel(UEvacVitalsViewModel* InViewModel, const int32 InLowHealth);

	/** Makes the bar fill up from zero again, for a HUD that has just appeared. */
	void Refill()
	{
		ShownShare = -1.f;
	}

protected:
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;

private:
	void Unbind();
	void Refresh();

	// Parts of Refresh. They need a view model.
	void RefreshSurvivor();
	void RefreshHealth();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Portrait;

	/** The thick line below the portrait, in the health color. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> PortraitLine;

	/** The thin frame around the portrait: faint, red when health is low. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> PortraitFrame;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ValueText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> PulseIcon;

	/** An image with the material M_UI_Bar. Its Percent is the health share. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Bar;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor AliveColor = FLinearColor::White;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor LowColor = FLinearColor(1.f, 0.076f, 0.04f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor FrameColor = FLinearColor(0.855f, 0.838f, 0.799f, 0.49f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FText DownText = INVTEXT("0");

	UPROPERTY(Transient)
	TObjectPtr<UEvacVitalsViewModel> ViewModel;

	int32 LowHealth = 0;

	/** Current bar length, 0 to 1. Negative makes the bar fill up from zero. */
	float ShownShare = -1.f;

	/** Target bar length, 0 to 1. */
	float WantedShare = 1.f;

	/** Whether the health shown is low and pulsing, and since when, in platform seconds. */
	bool bShownLow = false;
	double BeatStart = 0.0;
};
