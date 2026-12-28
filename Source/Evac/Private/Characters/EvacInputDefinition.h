#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EvacInputDefinition.generated.h"

class UInputAction;

/** The input actions of a survivor on foot. The controls bind them, and the HUD looks up their keys. */
UCLASS(BlueprintType, Const)
class UEvacInputDefinition final : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Returns the action that draws the weapon at an inventory place, see FEvacInventory. Null for an invalid place. */
	const UInputAction* GetPlaceAction(const int32 Place) const
	{
		return PlaceActions.IsValidIndex(Place) ? PlaceActions[Place].Get() : nullptr;
	}

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Two axes: X to the right, Y ahead. */
	UPROPERTY(EditDefaultsOnly, Category = "Move")
	TObjectPtr<UInputAction> MoveAction;

	/** Two axes, from the mouse and the right stick. The mapping context scales them. */
	UPROPERTY(EditDefaultsOnly, Category = "Move")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Move")
	TObjectPtr<UInputAction> JumpAction;

	/** Keyboard. Sprints while held. */
	UPROPERTY(EditDefaultsOnly, Category = "Move")
	TObjectPtr<UInputAction> SprintHoldAction;

	/** Gamepad. One press sprints until the character stops. */
	UPROPERTY(EditDefaultsOnly, Category = "Move")
	TObjectPtr<UInputAction> SprintToggleAction;

	/** One press crouches, the next one stands up. */
	UPROPERTY(EditDefaultsOnly, Category = "Move")
	TObjectPtr<UInputAction> CrouchAction;

	/** Rolls in the direction of the stick. */
	UPROPERTY(EditDefaultsOnly, Category = "Move")
	TObjectPtr<UInputAction> DodgeAction;

	/** One button for both presses and holds. The target decides which one it needs. */
	UPROPERTY(EditDefaultsOnly, Category = "Interact")
	TObjectPtr<UInputAction> InteractAction;

	/** Swings the tool or fires the gun in hand. Another press during a swing queues the next blow of the combo. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	TObjectPtr<UInputAction> AttackAction;

	/** Aims down the sights while held. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	TObjectPtr<UInputAction> AimAction;

	/** Leans left while aiming. Otherwise the same key drops the weapon. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	TObjectPtr<UInputAction> LeanLeftAction;

	/** Leans right while aiming. Otherwise the same key interacts. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	TObjectPtr<UInputAction> LeanRightAction;

	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	TObjectPtr<UInputAction> ReloadAction;

	/** Shows the arc while held, and throws on release. */
	UPROPERTY(EditDefaultsOnly, Category = "Combat")
	TObjectPtr<UInputAction> GrenadeAction;

	/** One per weapon place, in order. Draws the weapon, or puts it away. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapons")
	TArray<TObjectPtr<UInputAction>> PlaceActions;

	/** The mouse wheel. Draws the weapon of the next or previous place, and never puts one away. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapons")
	TObjectPtr<UInputAction> CycleWeaponAction;

	UPROPERTY(EditDefaultsOnly, Category = "Weapons")
	TObjectPtr<UInputAction> DropWeaponAction;
};
