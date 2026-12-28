#include "CommonActivatableWidget.h"
#include "CommonInputModeTypes.h"
#include "Containers/Ticker.h"
#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EvacDebug.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "Input/UIActionBindingHandle.h"
#include "InputCoreTypes.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/SViewport.h"

/**
 * A console command for test scripts. It presses a key through Slate, the same way as a keyboard or a gamepad does, so the key
 * goes to the focused widget, an unused arrow key becomes navigation, and Enter presses a button.
 *
 *     Evac.UI.Key Right             (Left, Up, Down, Enter, Escape, or any key name: Gamepad_FaceButton_Bottom...)
 *     Evac.UI.Key Right 3           (three presses)
 *     Evac.UI.Key W hold 2          (one press, held for 2 s)
 */
namespace EvacUIKey
{
	/** Frames between changes of the key state. If a press and its release happen in one frame, some widgets miss them. */
	constexpr int32 FramesPerChange = 2;

	/** Upper limits: the duration of a hold, s, and the number of presses in a row. */
	constexpr float LongestHold = 30.f;
	constexpr int32 MostPresses = 20;

	/** The presses requested by one call of the command. */
	struct FPress
	{
		FKey Key;

		/** Presses left to make, including the current one. */
		int32 Left = 1;

		/** Frames since the key last went down or up. */
		int32 Frame = 0;
		bool bDown = false;

		/** How much longer the key has to stay down, s. At 0 it stays down for FramesPerChange. */
		float HoldSeconds = 0.f;
	};

	/**
	 * Advances the presses by one frame: the key goes down, then up, as many times as requested. Returns false after the last
	 * one.
	 */
	static bool Step(FPress& Press, const float DeltaSeconds)
	{
		if (!FSlateApplication::IsInitialized())
		{
			return false;
		}
		FSlateApplication& Slate = FSlateApplication::Get();
		if (Press.bDown && Press.HoldSeconds > 0.f)
		{
			Press.HoldSeconds -= DeltaSeconds;
			return true;
		}
		if (++Press.Frame < FramesPerChange)
		{
			return true;
		}
		Press.Frame = 0;
		const FKeyEvent Event(Press.Key, Slate.GetModifierKeys(), uint32(0), /*bInIsRepeat=*/false, 0, 0);
		if (!Press.bDown)
		{
			Slate.ProcessKeyDownEvent(Event);
			Press.bDown = true;
			return true;
		}
		Slate.ProcessKeyUpEvent(Event);
		Press.bDown = false;
		return --Press.Left > 0;
	}

	/** Whether the screen handles the keys itself. A screen in the game's input mode leaves them to the viewport. */
	static bool IsMenuScreen(const UCommonActivatableWidget* Screen)
	{
		if (!IsValid(Screen))
		{
			return false;
		}
		const TOptional<FUIInputConfig> Config = Screen->GetDesiredInputConfig();
		return !Config.IsSet() || Config->GetInputMode() != ECommonInputMode::Game;
	}

	/**
	 * If the focus is in another window, moves it to the open menu screen of that world, or to its viewport. The keys go wherever
	 * Slate's focus is, and with two players in the editor that can be the other player's window.
	 */
	static void FocusWorld(UWorld* World)
	{
		UGameViewportClient* Viewport = IsValid(World) ? World->GetGameViewport() : nullptr;
		const TSharedPtr<SViewport> ViewportWidget = IsValid(Viewport) ? Viewport->GetGameViewportWidget() : nullptr;
		if (!ViewportWidget.IsValid() || !FSlateApplication::IsInitialized())
		{
			return;
		}
		FSlateApplication& Slate = FSlateApplication::Get();
		const TSharedPtr<SWindow> Window = Slate.FindWidgetWindow(ViewportWidget.ToSharedRef());
		const TSharedPtr<SWidget> Focused = Slate.GetUserFocusedWidget(0);
		if (Focused.IsValid() && Slate.FindWidgetWindow(Focused.ToSharedRef()) == Window)
		{
			return;
		}
		for (TObjectIterator<UCommonActivatableWidget> It; It; ++It)
		{
			if (It->GetWorld() == World && It->IsActivated() && IsMenuScreen(*It))
			{
				UWidget* Target = It->GetDesiredFocusTarget();
				UWidget* Focusable = IsValid(Target) ? Target : static_cast<UWidget*>(*It);
				Focusable->SetFocus();
				UE_LOG(LogEvacDebug, Log, TEXT("Evac.UI.Key: focus to %s in %s"), *GetNameSafe(Focusable), *World->GetName());
				return;
			}
		}
		Slate.SetUserFocus(0, ViewportWidget, EFocusCause::SetDirectly);
	}

	static void Run(const TArray<FString>& Args, UWorld* World)
	{
		FocusWorld(World);
		if (Args.IsEmpty())
		{
			UE_LOG(LogEvacDebug, Warning, TEXT("Evac.UI.Key: name a key, for example Evac.UI.Key Right"));
			return;
		}
		FString Name = Args[0];
		// "Esc" is the only short name. Anything else has to be the key's own name.
		if (Name.Equals(TEXT("Esc"), ESearchCase::IgnoreCase))
		{
			Name = TEXT("Escape");
		}
		const FKey Key(*Name);
		if (!Key.IsValid())
		{
			UE_LOG(LogEvacDebug, Warning, TEXT("Evac.UI.Key: no key named %s"), *Name);
			return;
		}
		FPress Press;
		Press.Key = Key;
		if (Args.Num() > 2 && Args[1].Equals(TEXT("hold"), ESearchCase::IgnoreCase))
		{
			Press.HoldSeconds = FMath::Clamp(FCString::Atof(*Args[2]), 0.f, LongestHold);
		}
		else if (Args.Num() > 1)
		{
			Press.Left = FMath::Clamp(FCString::Atoi(*Args[1]), 1, MostPresses);
		}
		UE_LOG(LogEvacDebug, Log, TEXT("Evac.UI.Key: %s x%d"), *Key.ToString(), Press.Left);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Press](float DeltaSeconds) mutable
		{
			return Step(Press, DeltaSeconds);
		}));
	}

	static FAutoConsoleCommandWithWorldAndArgs Command(
		TEXT("Evac.UI.Key"),
		TEXT("Stands: presses a key through Slate as from the keyboard or a gamepad (menus). Evac.UI.Key <Key> [times] or <Key> hold <seconds>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Run));
}
