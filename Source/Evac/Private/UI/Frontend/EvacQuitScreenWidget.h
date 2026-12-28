#pragma once

#include "CoreMinimal.h"
#include "UI/Common/EvacScreenWidget.h"
#include "EvacQuitScreenWidget.generated.h"

class UEvacButtonWidget;
class UWidget;

/** "Quit game?" over the main menu's picture, so that one wrong press does not close the game. */
UCLASS()
class UEvacQuitScreenWidget : public UEvacScreenWidget
{
	GENERATED_BODY()

public:
	UEvacQuitScreenWidget();

protected:
	virtual void NativeOnInitialized() override;

	/** Closes right away: the menu under it shows the same picture, which would flicker during a fade. */
	virtual bool NativeOnHandleBackAction() override
	{
		DeactivateWidget();
		return true;
	}
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual bool ShouldOpenThroughSmoke() const override
	{
		return false;
	}

	/** The main menu under it shows the same picture. */
	virtual bool ShouldKeepPicture() const override
	{
		return true;
	}

private:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> CancelButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> QuitButton;

	/** The close button in the corner, for the mouse. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> CloseButton;
};
