#include "Cheats/EvacPlayerCheats.h"

#include "Cheats/EvacHUDReferences.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "EvacDebug.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "UI/Game/EvacHUD.h"
#include "UI/Game/EvacHUDStandIn.h"
#include "UObject/SoftObjectPath.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"

namespace EvacPlayerCheats
{
	/**
	 * The project's input actions that the commands press. The character references them, so they are loaded while it is in play.
	 */
	const TCHAR* const MoveAction = TEXT("/Game/Evac/Input/Actions/IA_Move.IA_Move");
	const TCHAR* const SprintAction = TEXT("/Game/Evac/Input/Actions/IA_SprintHold.IA_SprintHold");
	const TCHAR* const JumpAction = TEXT("/Game/Evac/Input/Actions/IA_Jump.IA_Jump");
	const TCHAR* const InteractAction = TEXT("/Game/Evac/Input/Actions/IA_Interact.IA_Interact");

	/** How long the jump key stays down, s, like a player's short press. */
	constexpr float JumpTapSeconds = 0.2f;

	static const UInputAction* FindAction(const TCHAR* Path)
	{
		const UInputAction* Action = Cast<UInputAction>(FSoftObjectPath(Path).ResolveObject());
		if (!IsValid(Action))
		{
			UE_LOG(LogEvacDebug, Warning, TEXT("Cheats: the input action %s is not loaded"), Path);
		}
		return Action;
	}
}

void UEvacPlayerCheats::EvacMove(float Forward, float Right, float Seconds)
{
	if (HoldStick(TEXT("EvacMove"), Forward, Right, Seconds))
	{
		// An earlier EvacSprint may still be holding the button.
		Release(EvacPlayerCheats::SprintAction);
	}
}

void UEvacPlayerCheats::EvacSprint(float Forward, float Right, float Seconds)
{
	if (HoldStick(TEXT("EvacSprint"), Forward, Right, Seconds))
	{
		Hold(EvacPlayerCheats::SprintAction, FInputActionValue(true), GetNow() + Seconds);
	}
}

void UEvacPlayerCheats::EvacTurn(float DegreesPerSecond, float Seconds)
{
	if (IsValid(FindSurvivor(TEXT("EvacTurn"))))
	{
		TurnRate = DegreesPerSecond;
		TurnEndTime = GetNow() + Seconds;
	}
}

void UEvacPlayerCheats::EvacJump()
{
	if (IsValid(FindSurvivor(TEXT("EvacJump"))))
	{
		Hold(EvacPlayerCheats::JumpAction, FInputActionValue(true), GetNow() + EvacPlayerCheats::JumpTapSeconds);
	}
}

void UEvacPlayerCheats::EvacInteract(float Seconds)
{
	if (IsValid(FindSurvivor(TEXT("EvacInteract"))))
	{
		Hold(EvacPlayerCheats::InteractAction, FInputActionValue(true), GetNow() + Seconds);
	}
}

TSharedPtr<SWindow> UEvacPlayerCheats::FindScreen(const FVector2D& InShare, FVector2D& OutPlace) const
{
	const APlayerController* PlayerController = GetPlayerController();
	const ULocalPlayer* LocalPlayer = IsValid(PlayerController) ? PlayerController->GetLocalPlayer() : nullptr;
	const UGameViewportClient* View = IsValid(LocalPlayer) ? LocalPlayer->ViewportClient.Get() : nullptr;
	const TSharedPtr<SViewport> Viewport = IsValid(View) ? View->GetGameViewportWidget() : nullptr;
	const TSharedPtr<SWindow> Window = IsValid(View) ? View->GetWindow() : nullptr;
	if (!Viewport || !Window || !FSlateApplication::IsInitialized())
	{
		UE_LOG(LogEvacDebug, Warning, TEXT("Cheats: %s has no game window to click"), *GetNameSafe(PlayerController));
		return nullptr;
	}
	const FGeometry& Geometry = Viewport->GetTickSpaceGeometry();
	OutPlace = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * InShare);
	return Window;
}

void UEvacPlayerCheats::EvacMouse(float X, float Y, int32 Phase)
{
	FVector2D Place = FVector2D::ZeroVector;
	const TSharedPtr<SWindow> Window = FindScreen(FVector2D(X, Y), Place);
	if (!Window)
	{
		return;
	}
	FSlateApplication& Slate = FSlateApplication::Get();
	switch (Phase)
	{
	case 0:
		Slate.OnMouseDown(Window->GetNativeWindow(), EMouseButtons::Left, Place);
		break;
	case 2:
		Slate.OnMouseDoubleClick(Window->GetNativeWindow(), EMouseButtons::Left, Place);
		break;
	default:
		Slate.OnMouseUp(EMouseButtons::Left, Place);
		break;
	}
}

void UEvacPlayerCheats::EvacFakeHUD(const FString& State)
{
	AEvacHUD* HUD = AEvacHUD::Get(GetPlayerController());
	if (!IsValid(HUD))
	{
		UE_LOG(LogEvacDebug, Warning, TEXT("EvacFakeHUD does nothing: %s has no HUD of the game"), *GetNameSafe(GetPlayerController()));
		return;
	}
	UEvacHUDStandIn* StandIn = NewObject<UEvacHUDStandIn>(HUD);
	const bool bKnown = FEvacHUDReferences::TryWrite(State, StandIn);
	HUD->SetStandIn(bKnown ? StandIn : nullptr);
	UE_LOG(LogEvacDebug, Log, TEXT("Cheats: the HUD shows %s"), bKnown ? *State : TEXT("the game"));
}

void UEvacPlayerCheats::Tick(const float DeltaTime)
{
	// Tickables tick after the controllers, so a value fed here is read by the next frame's input.
	const double Now = GetNow();
	UEnhancedInputLocalPlayerSubsystem* Input = GetInput();
	for (TMap<TWeakObjectPtr<const UInputAction>, FHeldAction>::TIterator It = HeldActions.CreateIterator(); It; ++It)
	{
		const UInputAction* Action = It->Key.Get();
		FHeldAction& Held = It->Value;
		if (!IsValid(Action) || !IsValid(Input) || (Held.bFed && Now >= Held.EndTime))
		{
			It.RemoveCurrent();
			continue;
		}
		Input->InjectInputForAction(Action, Held.Value, {}, {});
		Held.bFed = true;
	}

	if (TurnRate != 0.f)
	{
		APlayerController* PlayerController = GetPlayerController();
		if (Now < TurnEndTime && IsValid(PlayerController))
		{
			PlayerController->AddYawInput(TurnRate * DeltaTime);
		}
		else
		{
			TurnRate = 0.f;
		}
	}
}

bool UEvacPlayerCheats::IsTickable() const
{
	return !HasAnyFlags(RF_ClassDefaultObject) && (!HeldActions.IsEmpty() || TurnRate != 0.f);
}

TStatId UEvacPlayerCheats::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UEvacPlayerCheats, STATGROUP_Tickables);
}

UWorld* UEvacPlayerCheats::GetTickableGameObjectWorld() const
{
	return GetWorld();
}

void UEvacPlayerCheats::RemovedFromCheatManager_Implementation()
{
	HeldActions.Reset();
	TurnRate = 0.f;
	Super::RemovedFromCheatManager_Implementation();
}

ACharacter* UEvacPlayerCheats::FindSurvivor(const TCHAR* Command) const
{
	const APlayerController* PlayerController = GetPlayerController();
	ACharacter* Survivor = IsValid(PlayerController) ? Cast<ACharacter>(PlayerController->GetPawn()) : nullptr;
	if (!IsValid(Survivor) || !IsValid(GetInput()))
	{
		UE_LOG(LogEvacDebug, Warning, TEXT("%s does nothing: %s controls no survivor on foot"), Command, *GetNameSafe(PlayerController));
		return nullptr;
	}
	return Survivor;
}

UEnhancedInputLocalPlayerSubsystem* UEvacPlayerCheats::GetInput() const
{
	const APlayerController* PlayerController = GetPlayerController();
	const ULocalPlayer* LocalPlayer = IsValid(PlayerController) ? PlayerController->GetLocalPlayer() : nullptr;
	return ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer);
}

bool UEvacPlayerCheats::HoldStick(const TCHAR* Command, const float Forward, const float Right, const float Seconds)
{
	if (!IsValid(FindSurvivor(Command)))
	{
		return false;
	}
	// X is right and Y is forward, as the stick reports them.
	const FVector2D Axis = FVector2D(Right, Forward).ClampAxes(-1.f, 1.f);
	Hold(EvacPlayerCheats::MoveAction, FInputActionValue(Axis), GetNow() + Seconds);
	return true;
}

void UEvacPlayerCheats::Hold(const TCHAR* ActionPath, const FInputActionValue& Value, const double EndTime)
{
	if (const UInputAction* Action = EvacPlayerCheats::FindAction(ActionPath))
	{
		FHeldAction& Held = HeldActions.FindOrAdd(Action);
		Held.Value = Value;
		Held.EndTime = EndTime;
		Held.bFed = false;
	}
}

void UEvacPlayerCheats::Release(const TCHAR* ActionPath)
{
	if (const UInputAction* Action = EvacPlayerCheats::FindAction(ActionPath))
	{
		HeldActions.Remove(Action);
	}
}

double UEvacPlayerCheats::GetNow() const
{
	const UWorld* World = GetWorld();
	return IsValid(World) ? World->GetTimeSeconds() : 0.0;
}
