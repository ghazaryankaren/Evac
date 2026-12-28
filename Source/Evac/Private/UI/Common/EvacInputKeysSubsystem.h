#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "EvacInputKeysSubsystem.generated.h"

class APlayerController;
class UInputAction;
enum class EEvacGamepadLabels : uint8;
struct FKey;

/** Knows which input device the player is using and which of its keys each action has, for the prompts and the HUD's buttons. */
UCLASS()
class UEvacInputKeysSubsystem final : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Null for a remote player. */
	static UEvacInputKeysSubsystem* Get(const APlayerController* Player);

	/** Returns the player's choice from the settings. */
	static EEvacGamepadLabels GetGamepadLabels();

	/** Returns the name as printed on the key. The engine's names for modifiers and gamepad buttons are too long. */
	static FText GetKeyName(const FKey& Key, const EEvacGamepadLabels Labels);

	/** Returns the first key of the device, or the first of all if the device has none. Invalid if there are no keys. */
	static FKey ChooseKey(const TArray<FKey>& Keys, const bool bGamepad);

	/** Call for real presses only: a stick at rest or a stray mouse move must not switch the prompts. */
	void SetUsingGamepad(const bool bGamepad);

	/** Whether the last key or button came from a gamepad. */
	bool IsUsingGamepad() const
	{
		return bUsingGamepad;
	}

	/** Returns the action's key on the current device, or on the other one if this one has none. Invalid if no key is mapped. */
	FKey GetKeyFor(const UInputAction* Action) const;

	/** Returns the name of the key from GetKeyFor, for prompts. Empty if no key is mapped. */
	FText GetKeyTextFor(const UInputAction* Action) const;

	/** Whether the key is mapped to the action now, on any device. */
	bool IsKeyFor(const UInputAction* Action, const FKey& Key) const;

	/** Whether any key of the action is down now. */
	bool IsHeld(const UInputAction* Action) const;

	/** Fires when the player switches devices, the actions get other keys or the gamepad's buttons get other names. */
	FSimpleMulticastDelegate OnKeysChanged;

private:
	UFUNCTION()
	void OnMappingsRebuilt();

	void OnSettingChanged();

	void TellKeysChanged();

	/** Empty for null and for an action with no key in the current mapping contexts. */
	TArray<FKey> FindKeys(const UInputAction* Action) const;

	bool bUsingGamepad = false;

	/** The names on the screen now. */
	EEvacGamepadLabels ShownLabels = EEvacGamepadLabels();
};
