#include "UI/Game/EvacPointerScreenWidget.h"

#include "Blueprint/WidgetTree.h"
#include "CommonInputModeTypes.h"
#include "Components/Overlay.h"
#include "EvacPlayerController.h"
#include "Input/UIActionBindingHandle.h"
#include "UI/Common/EvacInputKeysSubsystem.h"

void UEvacPointerScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!IsValid(WidgetTree->RootWidget))
	{
		// A screen with no widgets does not tick, and the tick watches the key.
		WidgetTree->RootWidget = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Nothing"));
	}
}

TOptional<FUIInputConfig> UEvacPointerScreenWidget::GetDesiredInputConfig() const
{
	// CommonUI shows the cursor when the viewport does not capture the mouse. Mode All keeps the game's input.
	FUIInputConfig Config(ECommonInputMode::All, EMouseCaptureMode::NoCapture, /*bInHideCursorDuringViewportCapture=*/false);
	Config.bIgnoreLookInput = true;
	return Config;
}

void UEvacPointerScreenWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Normally the key's release ends the mode through the character's input. This catches a release that a menu consumed.
	const AEvacPlayerController* Player = Cast<AEvacPlayerController>(GetOwningPlayer());
	const UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(Player);
	if (IsActivated() && IsValid(Keys) && !Keys->IsHeld(Player->GetPointerModeAction()))
	{
		DeactivateWidget();
	}
}
