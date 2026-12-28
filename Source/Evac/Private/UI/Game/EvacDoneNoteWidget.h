#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EvacDoneNoteWidget.generated.h"

class UEvacObjectiveViewModel;
class UTextBlock;
class UWidget;

/**
 * The note about an objective just completed. It sits where the interaction prompt goes and moves above the prompt when there is
 * one. Must be in a canvas panel, at the bottom edge of the screen.
 */
UCLASS()
class UEvacDoneNoteWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** A null model keeps the last look. */
	void SetViewModel(UEvacObjectiveViewModel* InViewModel);

protected:
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;

private:
	void Unbind();
	void Refresh();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> DoneBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DoneText;

	UPROPERTY(Transient)
	TObjectPtr<UEvacObjectiveViewModel> ViewModel;
};
