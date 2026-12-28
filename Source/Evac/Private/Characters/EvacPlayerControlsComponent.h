#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvacPlayerControlsComponent.generated.h"

class AEvacSurvivorCharacter;
class UEnhancedInputComponent;
class UEvacInputDefinition;
struct FInputActionValue;
enum class EEvacAbilityInputID : uint8;
struct FGameplayTag;

/**
 * Turns the local player's input into the survivor's actions: binds the input actions and keeps the state that only input needs,
 * such as the held buttons. Sits idle on the bot and on the other player's copy.
 */
UCLASS(ClassGroup = (Evac))
class UEvacPlayerControlsComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvacPlayerControlsComponent();

	/** Runs only while the grenade button is held. */
	virtual void TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Handlers in the same frame run in binding order, and some keys have two of them. */
	void BindInput(UEnhancedInputComponent* Input);

	/** Clears the held buttons when the player leaves the survivor. Does not end the abilities that they started. */
	void ForgetHeldInput();

	/** Goes on with the burst of an automatic weapon if the attack button is still held, such as after a reload or a throw. */
	void ResumeHeldFire();

protected:
	virtual void BeginPlay() override;

private:
	/** Never null: only a survivor has this component. */
	AEvacSurvivorCharacter* GetOwningSurvivor() const;

	void BindMove(UEnhancedInputComponent* Input, const UEvacInputDefinition* Actions);
	void BindStance(UEnhancedInputComponent* Input, const UEvacInputDefinition* Actions);
	void BindCombat(UEnhancedInputComponent* Input, const UEvacInputDefinition* Actions);

	void OnMove(const FInputActionValue& Value);
	void OnMoveReleased();
	void OnLook(const FInputActionValue& Value);
	void OnJumpPressed();

	/** Called when the keyboard's sprint key is pressed or released. */
	void OnSprintHeld(const bool bHeld);
	void OnSprintToggled();
	void OnCrouchPressed();

	/** True during a roll, a swing and an interaction: they are played standing, so the jump and crouch buttons do nothing. */
	bool IsStanceLocked() const;

	void OnDodgePressed();

	/** -1 left, 1 right. */
	void OnLeanPressed(const int32 Side);

	/** -1 left, 1 right. The other button may still be held. */
	void OnLeanReleased(const int32 Side);

	void OnInteractPressed();
	void OnInteractReleased();
	void OnAttackPressed();
	void OnAimPressed();
	void OnAimReleased();
	void OnGrenadePressed();
	void OnGrenadeReleased();
	void OnAbilityPressed(const EEvacAbilityInputID Ability);
	void OnAbilityReleased(const EEvacAbilityInputID Ability);
	void OnPlacePressed(const int32 Place);
	void OnCycleWeapon(const FInputActionValue& Value);
	void OnDropWeapon();

	/** Moves relative to the camera: X to the right, Y ahead. Cancels a held interaction. */
	void Walk(const FVector2D& Axis);

	/** Whether the stick has been pushed anew since the swing began, see SwingMoveAxis. */
	bool IsNewMoveDuringSwing(const FVector2D& Axis) const;

	/** Passes the combined request of both sprint inputs to the movement component. */
	void UpdateSprintRequest();

	/**
	 * Called when State.Throwing appears or goes. The abilities do not resume the fire themselves: on the guest's machine the server
	 * may end the throw of the smoke before the guest's own copy of the ability is done.
	 */
	void OnThrowingChanged(const FGameplayTag Tag, const int32 NewCount);

	/** With the pointer key held, clicks go to the HUD, even where they miss its buttons. */
	bool AreClicksIgnored() const;

	/** Whether a throw could start now, by the ability's own checks. */
	bool CanThrowGrenade() const;

	/** Hides the arc and clears the held button. */
	void StopThrowPreview();

	/** Whether each lean button is held, left then right. */
	bool bLeanHeld[2] = { false, false };

	bool bSprintHeld = false;

	bool bSprintToggled = false;

	/** Stick value from the last move event. */
	FVector2D LastMoveAxis = FVector2D::ZeroVector;

	/**
	 * Stick value when the swing of a tool began. A new push or a clear turn of the stick interrupts the swing. Simply holding
	 * the stick from before the swing does not, or nobody could swing on the run.
	 */
	FVector2D SwingMoveAxis = FVector2D::ZeroVector;

	/** Whether SwingMoveAxis belongs to the current swing. */
	bool bSwingMoveAxisTaken = false;

	/** World time when the grenade button was pressed, s. Below 0 while it is not held. */
	double ThrowHeldSince = -1.0;
};
