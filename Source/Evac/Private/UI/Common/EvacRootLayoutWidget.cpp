#include "UI/Common/EvacRootLayoutWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Evac.h"
#include "GameFramework/PlayerController.h"

UEvacRootLayoutWidget* UEvacRootLayoutWidget::Create(APlayerController* Player)
{
	if (!IsValid(Player) || !Player->IsLocalController())
	{
		return nullptr;
	}
	UEvacRootLayoutWidget* Layout = CreateWidget<UEvacRootLayoutWidget>(Player, UEvacRootLayoutWidget::StaticClass());
	if (!IsValid(Layout))
	{
		UE_LOG(LogEvac, Error, TEXT("Menu: the layout of %s could not be made, no menu will open"), *GetNameSafe(Player));
		return nullptr;
	}
	// Over the HUD and the prompts.
	constexpr int32 LayoutZOrder = 50;
	Layout->AddToViewport(LayoutZOrder);
	return Layout;
}

void UEvacRootLayoutWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!IsValid(WidgetTree->RootWidget))
	{
		UOverlay* Layers = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Layers"));
		WidgetTree->RootWidget = Layers;
		UClass* StackClass = UCommonActivatableWidgetStack::StaticClass();
		GameStack = WidgetTree->ConstructWidget<UCommonActivatableWidgetStack>(StackClass, TEXT("GameScreens"));
		MenuStack = WidgetTree->ConstructWidget<UCommonActivatableWidgetStack>(StackClass, TEXT("MenuScreens"));
		for (UCommonActivatableWidgetStack* Stack : { GameStack.Get(), MenuStack.Get() })
		{
			// The screens fade by themselves (UEvacScreenWidget), and the stack's own cross-fade would come on top of that.
			Stack->SetTransitionDuration(0.f);
			if (UOverlaySlot* StackSlot = Layers->AddChildToOverlay(Stack))
			{
				StackSlot->SetHorizontalAlignment(HAlign_Fill);
				StackSlot->SetVerticalAlignment(VAlign_Fill);
			}
			// The layout covers the HUD, so its own panels let clicks through to the HUD's buttons. The menus still take them.
			Stack->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
		Layers->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}
