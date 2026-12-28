#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "CommonUserWidget.h"
#include "UI/Common/EvacScreenWidget.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "EvacRootLayoutWidget.generated.h"

class APlayerController;

/**
 * Holds one local player's screens in two stacks: the game's screen in the lower one, the menus in the upper one. CommonUI picks
 * the screen whose input config applies by its paint layer, so in a single stack the game's config would stay active under a
 * menu.
 */
UCLASS()
class UEvacRootLayoutWidget final : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	/** Opens a menu of this class on top of the others. Returns null without a class or if the layout is not set up. */
	template <typename ScreenT>
	ScreenT* Push(const TSubclassOf<UCommonActivatableWidget> Class = ScreenT::StaticClass())
	{
		return PushOn<ScreenT>(MenuStack, Class);
	}

	/** Opens the screen that lies under the menus during play. Returns null without a class or if the layout is not set up. */
	template <typename ScreenT>
	ScreenT* PushGame(const TSubclassOf<UCommonActivatableWidget> Class = ScreenT::StaticClass())
	{
		return PushOn<ScreenT>(GameStack, Class);
	}

	UCommonActivatableWidgetStack* GetStack() const
	{
		return MenuStack;
	}

	/** Returns the layout's top menu if it is of this class, otherwise null. Layout may be null. */
	template <typename ScreenT>
	static ScreenT* GetFrontScreen(const UEvacRootLayoutWidget* Layout)
	{
		const UCommonActivatableWidgetStack* Stack = IsValid(Layout) ? Layout->GetStack() : nullptr;
		return IsValid(Stack) ? Cast<ScreenT>(Stack->GetActiveWidget()) : nullptr;
	}

	/** Creates a player's layout and adds it to the screen. Returns null for a remote player. */
	static UEvacRootLayoutWidget* Create(APlayerController* Player);

protected:
	virtual void NativeOnInitialized() override;

private:
	/** Opens a screen of this class on a stack and tells it its layout. Returns null without a stack or a class. */
	template <typename ScreenT>
	ScreenT* PushOn(UCommonActivatableWidgetStack* Stack, const TSubclassOf<UCommonActivatableWidget> Class)
	{
		if (!IsValid(Stack) || !IsValid(Class))
		{
			return nullptr;
		}
		return Stack->AddWidget<ScreenT>(Class, [this](ScreenT& Screen)
		{
			// Cast through the common base: the game's screen is not a UEvacScreenWidget, and a cast between unrelated types
			// gives a warning.
			if (UEvacScreenWidget* AsScreen = Cast<UEvacScreenWidget>(static_cast<UCommonActivatableWidget*>(&Screen)))
			{
				AsScreen->SetRoot(this);
			}
		});
	}

	UPROPERTY(Transient)
	TObjectPtr<UCommonActivatableWidgetStack> GameStack;

	UPROPERTY(Transient)
	TObjectPtr<UCommonActivatableWidgetStack> MenuStack;
};
