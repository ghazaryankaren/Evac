#pragma once

#include "CoreMinimal.h"
#include "UI/Game/EvacGameScreenWidget.h"
#include "EvacPointerScreenWidget.generated.h"

/**
 * The screen over the game while the pointer key is held. The cursor is visible and the camera stands still, so the mouse can
 * click the HUD's screen buttons. The game keeps the rest of its input, including the release of the key.
 */
UCLASS()
class UEvacPointerScreenWidget final : public UEvacGameScreenWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

	/** Closes the screen once the key is up, even if a menu over it consumed the release. */
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;
};
