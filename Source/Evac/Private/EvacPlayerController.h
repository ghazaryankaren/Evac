#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "GameFramework/PlayerController.h"
#include "UI/Game/EvacHitMarks.h"
#include "EvacPlayerController.generated.h"

class AActor;
class AEvacSurvivorCharacter;
class APawn;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

/** The player controller for the match. At the wheel it possesses the vehicle, not the survivor. */
UCLASS(Abstract)
class AEvacPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;

	/** Look input, scaled by the player's mouse sensitivity, both on foot and in a vehicle. */
	virtual void AddYawInput(const float Value) override;
	virtual void AddPitchInput(const float Value) override;

	/**
	 * Returns the player behind a survivor: the survivor's own controller, or the vehicle's when they are at the wheel. Null for
	 * the bot and for an enemy. Works on the server and on the player's own machine.
	 */
	static AEvacPlayerController* FindFor(const AEvacSurvivorCharacter* Survivor);

	/** Server only. Shows the player where a hit came from, unless their screen has just shown the same direction. */
	void TellHit(const FVector& From);

	/** Shows this player a message about their vehicle, such as why they cannot get out. Local player only. */
	void ShowVehicleMessage(const FText& Message);

	/** Returns this player's survivor: the pawn, or the driver of the vehicle that the player drives. Null without one. */
	AEvacSurvivorCharacter* GetSurvivorCharacter() const;

	const UInputAction* GetInventoryAction() const
	{
		return InventoryAction;
	}

	const UInputAction* GetPointerModeAction() const
	{
		return PointerModeAction;
	}

	/** Presses and releases an action for one frame, as its key would. For the HUD's on-screen buttons. */
	void PressScreenAction(const UInputAction* Action);

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	/**
	 * Called when the player leaves the game. A driver gets out, and the bot takes over their survivor, who would otherwise
	 * disappear.
	 */
	virtual void PawnLeavingGame() override;

	/**
	 * A seated survivor is seen through the vehicle's camera. Without this, a player who takes over a seated survivor would look
	 * at the character.
	 */
	virtual void AutoManageActiveCameraTarget(AActor* SuggestedTarget) override;

private:
	/** Reliable, because in a big fight the client's channel is full, and an unreliable call would come late or not at all. */
	UFUNCTION(Client, Reliable)
	void ClientNoteHit(FVector_NetQuantize From);

	/** Applies the input of the new pawn and tells the HUD about it. */
	UFUNCTION()
	void OnPlayerPawnChanged(APawn* PreviousPawn, APawn* PossessedPawn);

	/** A passenger needs different input than a survivor on foot. */
	void OnVehicleChanged();

	void OnPause(const FInputActionValue& Value);
	void OnInventory(const FInputActionValue& Value);
	void OnPointerModeStarted(const FInputActionValue& Value);
	void OnPointerModeReleased(const FInputActionValue& Value);

	void ApplyMappingContextsFor(const APawn* ControlledPawn);

	/** Returns the mapping contexts for a pawn: a vehicle, a seated survivor, or one on foot. Null counts as on foot. */
	const TArray<TObjectPtr<UInputMappingContext>>& GetMappingContextsFor(const APawn* ControlledPawn) const;

	/** The camera tilts up and down by no more than this. No pose could aim a barrel straight up or down. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Camera", meta = (ClampMin = "10", ClampMax = "89", Units = "deg"))
	float MaxLookPitch = 70.f;

	/** The contexts on foot, for both the keyboard and the gamepad. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Input")
	TArray<TObjectPtr<UInputMappingContext>> DefaultMappingContexts;

	/** The contexts at the wheel, which replace the ones on foot. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Input")
	TArray<TObjectPtr<UInputMappingContext>> VehicleMappingContexts;

	/** The contexts in the passenger seat: looking and getting out. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Input")
	TArray<TObjectPtr<UInputMappingContext>> PassengerMappingContexts;

	/** Opens the menu during the game. Belongs in every context, because a player may pause on foot and in any seat. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Input")
	TObjectPtr<UInputAction> PauseAction;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Input")
	TObjectPtr<UInputAction> InventoryAction;

	/** While held, the mouse cursor shows, the camera stays still, and attacks wait. For clicking the HUD's buttons. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Input")
	TObjectPtr<UInputAction> PointerModeAction;

	/** The hits that the server has already told this player about. */
	FEvacHitMarks ToldHits;
};
