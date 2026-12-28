#include "UI/Game/EvacGameScreenWidget.h"

#include "CommonInputModeTypes.h"
#include "Input/UIActionBindingHandle.h"

TOptional<FUIInputConfig> UEvacGameScreenWidget::GetDesiredInputConfig() const
{
	// Not CapturePermanently_IncludingInitialMouseDown: with it CommonUI turns the gamepad's A button into a mouse click, and
	// the survivor shoots instead of jumping.
	return FUIInputConfig(ECommonInputMode::Game, EMouseCaptureMode::CapturePermanently);
}

void UEvacGameScreenWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}
