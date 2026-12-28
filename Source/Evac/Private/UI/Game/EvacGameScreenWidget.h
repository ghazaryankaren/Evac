#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "EvacGameScreenWidget.generated.h"

/**
 * The screen under the menus during play. It shows nothing. It gives the input and the mouse back to the game when the last menu
 * closes, because CommonUI takes the input config from the top screen.
 */
UCLASS()
class UEvacGameScreenWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

protected:
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

	/** Lets clicks through to the screen buttons of the HUD, which lies under the layout. */
	virtual void NativeOnActivated() override;
};
