#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CheatManager.h"
#include "InputActionValue.h"
#include "Tickable.h"
#include "EvacPlayerCheats.generated.h"

class ACharacter;
class SWindow;
class UEnhancedInputLocalPlayerSubsystem;
class UInputAction;

/**
 * Console commands that play the survivor for tests and recordings without a person at the controls, and one that shows the HUD
 * of a reference picture. The ones that play feed values into the same input actions as the keyboard, so on a client the result
 * goes through real prediction and replication.
 *
 * The input reaches the character in the next frame, outside the editor script's call, because inside it every RPC runs locally.
 */
UCLASS(NotBlueprintable)
class UEvacPlayerCheats final : public UCheatManagerExtension, public FTickableGameObject
{
	GENERATED_BODY()

public:
	/** Moves the survivor relative to the camera. Forward is -1 (back) to 1 (forward), Right is -1 (left) to 1 (right). */
	UFUNCTION(Exec)
	void EvacMove(float Forward, float Right, float Seconds);

	/** EvacMove with the sprint button held. */
	UFUNCTION(Exec)
	void EvacSprint(float Forward, float Right, float Seconds);

	/** Turns the camera at a steady rate. Positive is to the right. */
	UFUNCTION(Exec)
	void EvacTurn(float DegreesPerSecond, float Seconds);

	UFUNCTION(Exec)
	void EvacJump();

	/** Presses the interact button and holds it for that long. 0 is a tap. */
	UFUNCTION(Exec)
	void EvacInteract(float Seconds);

	/**
	 * Presses or releases the left mouse button on this player's screen. The click goes through the widgets, like a real one.
	 *
	 * @param X Position as a share of the screen width, 0 to 1.
	 * @param Y Position as a share of the screen height, 0 to 1.
	 * @param Phase 0 presses, 1 releases, 2 presses again as a double click.
	 */
	UFUNCTION(Exec)
	void EvacMouse(float X, float Y, int32 Phase);

	/**
	 * Shows the HUD and the prompt of one reference picture instead of the game's own: shelter, fight, drive, hold, teammate or
	 * down. Any other word gives the HUD back to the game.
	 */
	UFUNCTION(Exec)
	void EvacFakeHUD(const FString& State);

	virtual void Tick(const float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;

protected:
	virtual void RemovedFromCheatManager_Implementation() override;

private:
	/**
	 * Returns the window of this player's game, or null. OutPlace is the desktop position of a point given as a share of the game's screen.
	 */
	TSharedPtr<SWindow> FindScreen(const FVector2D& InShare, FVector2D& OutPlace) const;

	/** An input action held down by a command. */
	struct FHeldAction
	{
		FInputActionValue Value;

		/** World time, s. The action is released at the first tick after it. */
		double EndTime = 0.0;

		/** Whether the value has been fed at least once, so that even a tap reaches the character. */
		bool bFed = false;
	};

	/**
	 * Returns the survivor on foot that the cheats control. Null in a vehicle or without one, in which case the log names the
	 * command.
	 */
	ACharacter* FindSurvivor(const TCHAR* Command) const;

	UEnhancedInputLocalPlayerSubsystem* GetInput() const;

	/** Holds the stick for that long. Returns false without a survivor on foot, in which case the log names the command. */
	bool HoldStick(const TCHAR* Command, const float Forward, const float Right, const float Seconds);

	/** Feeds the value to the action from the next frame until EndTime, world time, s. */
	void Hold(const TCHAR* ActionPath, const FInputActionValue& Value, const double EndTime);

	void Release(const TCHAR* ActionPath);
	double GetNow() const;

	TMap<TWeakObjectPtr<const UInputAction>, FHeldAction> HeldActions;

	float TurnRate = 0.f;
	double TurnEndTime = 0.0;
};
