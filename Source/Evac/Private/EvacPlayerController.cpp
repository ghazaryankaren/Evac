#include "EvacPlayerController.h"

#include "Camera/PlayerCameraManager.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Components/InputComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Evac.h"
#include "EvacGameMode.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Match/EvacBotSurvivorComponent.h"
#include "Settings/EvacUserSettings.h"
#include "UI/Common/EvacInputKeysSubsystem.h"
#include "UI/Game/EvacHUD.h"
#include "Vehicle/EvacGasCan.h"
#include "Vehicle/EvacRiderComponent.h"
#include "Vehicle/EvacVehicle.h"

void AEvacPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalPlayerController())
	{
		return;
	}
	if (IsValid(PlayerCameraManager))
	{
		PlayerCameraManager->ViewPitchMin = -MaxLookPitch;
		PlayerCameraManager->ViewPitchMax = MaxLookPitch;
	}
	OnPossessedPawnChanged.AddDynamic(this, &AEvacPlayerController::OnPlayerPawnChanged);
	OnPlayerPawnChanged(nullptr, GetPawn());
}

void AEvacPlayerController::OnPlayerPawnChanged(APawn* PreviousPawn, APawn* PossessedPawn)
{
	if (AEvacSurvivorCharacter* Previous = Cast<AEvacSurvivorCharacter>(PreviousPawn))
	{
		Previous->GetRider()->OnVehicleChanged.RemoveAll(this);
	}
	if (AEvacSurvivorCharacter* Survivor = Cast<AEvacSurvivorCharacter>(PossessedPawn))
	{
		// The engine may report the same pawn again, with no previous one.
		Survivor->GetRider()->OnVehicleChanged.RemoveAll(this);
		Survivor->GetRider()->OnVehicleChanged.AddUObject(this, &AEvacPlayerController::OnVehicleChanged);
	}
	ApplyMappingContextsFor(PossessedPawn);
	if (AEvacHUD* HUD = GetHUD<AEvacHUD>())
	{
		HUD->FollowSoon();
	}
}

AEvacSurvivorCharacter* AEvacPlayerController::GetSurvivorCharacter() const
{
	if (AEvacVehicle* Vehicle = Cast<AEvacVehicle>(GetPawn()))
	{
		return Vehicle->GetDriver();
	}
	return Cast<AEvacSurvivorCharacter>(GetPawn());
}

AEvacPlayerController* AEvacPlayerController::FindFor(const AEvacSurvivorCharacter* Survivor)
{
	if (!IsValid(Survivor))
	{
		return nullptr;
	}
	if (AEvacPlayerController* Own = Cast<AEvacPlayerController>(Survivor->GetController()))
	{
		return Own;
	}
	const AEvacVehicle* Vehicle = Cast<AEvacVehicle>(Survivor->GetCurrentVehicle());
	const bool bDrives = IsValid(Vehicle) && Vehicle->GetDriver() == Survivor;
	return bDrives ? Cast<AEvacPlayerController>(Vehicle->GetController()) : nullptr;
}

void AEvacPlayerController::TellHit(const FVector& From)
{
	// Much shorter than the time an arc stays fully visible on screen, so the hits skipped in between change nothing there, s.
	constexpr double LeastTimeBetween = 0.25;
	const AEvacSurvivorCharacter* Survivor = GetSurvivorCharacter();
	if (!IsValid(Survivor))
	{
		return;
	}
	const FVector Body = Survivor->GetActorLocation();
	const double Now = GetWorld()->GetTimeSeconds();
	if (ToldHits.HasFrom(From, Body, Now - LeastTimeBetween))
	{
		return;
	}
	ToldHits.Note(From, Body, Now);
	ClientNoteHit(From);
}

void AEvacPlayerController::ClientNoteHit_Implementation(FVector_NetQuantize From)
{
	if (AEvacHUD* HUD = GetHUD<AEvacHUD>())
	{
		HUD->NoteHit(From);
	}
}

void AEvacPlayerController::ShowVehicleMessage(const FText& Message)
{
	if (AEvacHUD* HUD = GetHUD<AEvacHUD>())
	{
		HUD->ShowVehicleMessage(Message);
	}
}

void AEvacPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (IsLocalPlayerController())
	{
		ApplyMappingContextsFor(GetPawn());
	}
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!IsValid(Input))
	{
		UE_LOG(LogEvac, Error, TEXT("%s: Enhanced Input component is missing, input is not bound."), *GetName());
		return;
	}
	// While a menu is open, its screen handles these keys.
	if (ensureMsgf(IsValid(PauseAction), TEXT("%s: no pause action is set"), *GetName()))
	{
		Input->BindAction(PauseAction, ETriggerEvent::Started, this, &AEvacPlayerController::OnPause);
	}
	if (ensureMsgf(IsValid(InventoryAction), TEXT("%s: no inventory action is set"), *GetName()))
	{
		Input->BindAction(InventoryAction, ETriggerEvent::Started, this, &AEvacPlayerController::OnInventory);
	}
	if (ensureMsgf(IsValid(PointerModeAction), TEXT("%s: no pointer mode action is set"), *GetName()))
	{
		Input->BindAction(PointerModeAction, ETriggerEvent::Started, this, &AEvacPlayerController::OnPointerModeStarted);
		Input->BindAction(PointerModeAction, ETriggerEvent::Completed, this, &AEvacPlayerController::OnPointerModeReleased);
		Input->BindAction(PointerModeAction, ETriggerEvent::Canceled, this, &AEvacPlayerController::OnPointerModeReleased);
	}
}

void AEvacPlayerController::OnPause(const FInputActionValue& Value)
{
	if (AEvacHUD* HUD = GetHUD<AEvacHUD>())
	{
		HUD->TogglePauseMenu();
	}
}

void AEvacPlayerController::OnInventory(const FInputActionValue& Value)
{
	if (AEvacHUD* HUD = GetHUD<AEvacHUD>())
	{
		HUD->ToggleInventory();
	}
}

void AEvacPlayerController::OnPointerModeStarted(const FInputActionValue& Value)
{
	if (AEvacHUD* HUD = GetHUD<AEvacHUD>())
	{
		HUD->SetPointerMode(true);
	}
}

void AEvacPlayerController::OnPointerModeReleased(const FInputActionValue& Value)
{
	if (AEvacHUD* HUD = GetHUD<AEvacHUD>())
	{
		HUD->SetPointerMode(false);
	}
}

void AEvacPlayerController::AddYawInput(const float Value)
{
	const UEvacUserSettings* Settings = UEvacUserSettings::Get();
	Super::AddYawInput(Value * (IsValid(Settings) ? Settings->GetMouseSensitivity() : 1.f));
}

void AEvacPlayerController::PressScreenAction(const UInputAction* Action)
{
	UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (!IsValid(Action) || !IsValid(Subsystem))
	{
		return;
	}
	// Injected for one frame, the action starts now and completes in the next one, like a key pressed and released.
	Subsystem->InjectInputForAction(Action, FInputActionValue(/*bInValue=*/true), {}, {});
}

void AEvacPlayerController::AddPitchInput(const float Value)
{
	const UEvacUserSettings* Settings = UEvacUserSettings::Get();
	Super::AddPitchInput(Value * (IsValid(Settings) ? Settings->GetMouseSensitivity() : 1.f));
}

void AEvacPlayerController::ApplyMappingContextsFor(const APawn* ControlledPawn)
{
	if (!IsLocalPlayerController())
	{
		return;
	}
	UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (!IsValid(Subsystem))
	{
		return;
	}

	const TArray<TObjectPtr<UInputMappingContext>>& Wanted = GetMappingContextsFor(ControlledPawn);
	for (const TArray<TObjectPtr<UInputMappingContext>>* Set :
		{ &DefaultMappingContexts, &VehicleMappingContexts, &PassengerMappingContexts })
	{
		if (Set == &Wanted)
		{
			continue;
		}
		for (UInputMappingContext* Context : *Set)
		{
			if (IsValid(Context) && !Wanted.Contains(Context))
			{
				Subsystem->RemoveMappingContext(Context);
			}
		}
	}
	for (UInputMappingContext* Context : Wanted)
	{
		if (IsValid(Context) && !Subsystem->HasMappingContext(Context))
		{
			Subsystem->AddMappingContext(Context, /*Priority=*/0);
		}
	}
}

const TArray<TObjectPtr<UInputMappingContext>>& AEvacPlayerController::GetMappingContextsFor(const APawn* ControlledPawn) const
{
	// One set at a time, because the same key interacts on foot and exits a vehicle.
	if (IsValid(ControlledPawn) && ControlledPawn->IsA<AEvacVehicle>())
	{
		return VehicleMappingContexts;
	}
	const AEvacSurvivorCharacter* Survivor = Cast<AEvacSurvivorCharacter>(ControlledPawn);
	const bool bPassenger = IsValid(Survivor) && Survivor->IsInVehicle();
	return bPassenger ? PassengerMappingContexts : DefaultMappingContexts;
}

void AEvacPlayerController::OnVehicleChanged()
{
	ApplyMappingContextsFor(GetPawn());
}

bool AEvacPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(this);
	if (Params.Event == IE_Pressed && IsValid(Keys))
	{
		Keys->SetUsingGamepad(Params.IsGamepad());
	}
	return Super::InputKey(Params);
}

void AEvacPlayerController::PawnLeavingGame()
{
	AEvacGameMode* GameMode = IsValid(GetWorld()) ? GetWorld()->GetAuthGameMode<AEvacGameMode>() : nullptr;
	AEvacSurvivorCharacter* Survivor = GetSurvivorCharacter();
	// A driver's pawn is the vehicle, and the engine would destroy it along with the player. The vehicle stays for the other
	// player. Unpossess it first, so that it stops and the survivor gets out with no controller to take over.
	AEvacVehicle* Vehicle = Cast<AEvacVehicle>(GetPawn());
	if (IsValid(Vehicle))
	{
		UnPossess();
		Vehicle->ExitOccupant(Survivor, /*bForced=*/true);
	}
	// The map has only one gas can. The bot would carry it forever, and a survivor who leaves would take it along.
	if (AEvacGasCan* GasCan = IsValid(Survivor) ? Survivor->GetCarriedGasCan() : nullptr)
	{
		GasCan->Drop();
	}
	if (IsValid(GameMode) && IsValid(Survivor) && GameMode->GetBotSurvivorComponent()->CanBotTakeOver(Survivor))
	{
		// Unpossessed, not destroyed, so that the bot can take over the survivor.
		UnPossess();
		GameMode->GetBotSurvivorComponent()->TakeOverByBot(Survivor);
		return;
	}
	if (IsValid(Vehicle) && IsValid(Survivor))
	{
		// Same as on foot without a bot: the survivor leaves with the player.
		Survivor->Destroy();
		return;
	}
	Super::PawnLeavingGame();
}

void AEvacPlayerController::AutoManageActiveCameraTarget(AActor* SuggestedTarget)
{
	const AEvacCharacter* Survivor = Cast<AEvacCharacter>(SuggestedTarget);
	AActor* Vehicle = IsValid(Survivor) ? Survivor->GetCurrentVehicle() : nullptr;
	Super::AutoManageActiveCameraTarget(IsValid(Vehicle) ? Vehicle : SuggestedTarget);
}
