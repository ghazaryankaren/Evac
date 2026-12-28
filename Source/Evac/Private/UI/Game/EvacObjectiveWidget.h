#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Game/EvacEntrance.h"
#include "EvacObjectiveWidget.generated.h"

class UEvacObjectiveViewModel;
class UImage;
class UTextBlock;
class UTexture2D;
class UWidget;

/** Shows what the player has to do, the warning below it and the helicopter's timer during the hold. */
UCLASS()
class UEvacObjectiveWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** A null model keeps the last look. */
	void SetViewModel(UEvacObjectiveViewModel* InViewModel);

	/** See FEvacEntrance::Hold. */
	void HoldEntrance(const bool bHold)
	{
		Entrance.Hold(bHold);
	}

	/** The objective and the warning. Hidden while there is no objective. */
	UWidget* GetMissionBox() const
	{
		return MissionBox;
	}

	UWidget* GetTimerBox() const
	{
		return TimerBox;
	}

protected:
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;

private:
	void Unbind();
	void Refresh();

	// Parts of Refresh. They need a view model.
	void RefreshMission();
	void RefreshTimer();
	void RefreshCount();
	void RefreshIcon();
	void RefreshWarning();

	void BlinkWarning(const float InDeltaTime);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> MissionBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MissionText;

	/** The objective's icon, and its number out of the total: "02 / 10". */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> MissionIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> CountBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CountText;

	/** The helicopter's timer. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> TimerBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> HoldSecondsText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> WarningBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WarningText;

	/** The dark plate of a calm warning, about the teammate or the helicopter. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> WarningPlate;

	/** The red plate of a warning about a wave or a downed teammate. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> AlarmPlate;

	/** Objective text during the hold, next to its timer. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FText HoldObjective;

	/** Objective icons by name. The names are those of UEvacMarkerWidget::IconTextures. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	TMap<FName, TObjectPtr<UTexture2D>> ObjectiveIcons;

	UPROPERTY(Transient)
	TObjectPtr<UEvacObjectiveViewModel> ViewModel;

	/** The objective slides in again whenever its text changes. */
	FEvacEntrance Entrance;
	FText ShownMission;

	/** Time since the wave warning appeared, s. Negative while it is hidden. */
	float WaveTime = -1.f;
};
