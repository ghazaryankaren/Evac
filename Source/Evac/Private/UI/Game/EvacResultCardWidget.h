#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "UI/Game/EvacResultsColumns.h"
#include "EvacResultCardWidget.generated.h"

class UImage;
class UTextBlock;
class UWidget;

/**
 * A participant's card on the results screen. A widget of its own because its numbers count up by themselves. The child widgets
 * come from the widget blueprint.
 */
UCLASS()
class UEvacResultCardWidget : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	/** Shows a participant and starts counting the numbers up from zero. */
	void SetResult(const FEvacResultsColumn& Result);

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;

private:
	/** Shows the four numbers at this fraction (0 to 1) of their final values. */
	void ShowNumbers(const float Share);

	/** How long the numbers count up, s. 0 shows them in full right away. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look", meta = (ClampMin = "0", Units = "s"))
	float CountSeconds = 1.26f;

	/** Delay before the count, while the screen fades in from black, s. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look", meta = (ClampMin = "0", Units = "s"))
	float CountDelay = 1.f;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Portrait;

	/** Header line and tint on the others' cards. The player's own card has OwnMark instead. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> OtherMark;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SurvivorText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PlayerText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> OwnMark;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> KillsText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> LiftsText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> FallsText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> AccuracyText;

	/** The participant shown, with the final numbers. */
	FEvacResultsColumn Shown;

	/** Time since the count began, including its delay, s. Negative once it is over. */
	float CountTime = -1.f;
};
