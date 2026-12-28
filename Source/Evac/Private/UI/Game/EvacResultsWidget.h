#pragma once

#include "CoreMinimal.h"
#include "UI/Common/EvacScreenWidget.h"
#include "EvacResultsWidget.generated.h"

class UEvacButtonWidget;
class UEvacResultCardWidget;
class UHorizontalBox;
class UTextBlock;
class UWidget;
struct FEvacResultsColumn;

/**
 * The results at the end of the match, filled in by AEvacHUD. It goes on the menu stack, which frees the mouse for the button
 * back to the main menu.
 */
UCLASS()
class UEvacResultsWidget : public UEvacScreenWidget
{
	GENERATED_BODY()

public:
	UEvacResultsWidget();

	/** Time is the match length, such as "4:12". */
	void SetResults(const FText& Title, const FText& Time, const TArray<FEvacResultsColumn>& Columns);

protected:
	virtual void NativeOnInitialized() override;
	virtual void SetupHints() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

	/** Slow at both ends, because the screen comes out of the black that the departure ends in. */
	virtual float EaseIntro(const float Share) const override
	{
		return FMath::SmoothStep(0.f, 1.f, Share);
	}
	virtual bool ShouldOpenThroughSmoke() const override
	{
		return false;
	}

private:
	void AddCard(const FEvacResultsColumn& Result);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TimeText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UHorizontalBox> ColumnsBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> MenuButton;

	/** Card of a participant. Without one, only the title and the time are shown. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	TSubclassOf<UEvacResultCardWidget> CardClass;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	float CardGap = 24.f;
};
