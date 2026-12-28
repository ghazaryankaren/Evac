#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Game/EvacEntrance.h"
#include "EvacGearWidget.generated.h"

class UButton;
class UEvacGearViewModel;
class UEvacKeyCapWidget;
class UEvacPlaceButtonWidget;
class UImage;
class UTextBlock;
class UWidget;

/**
 * Shows what the player holds and drives, along with the screen buttons for the mouse while the pointer key is held. Each button
 * triggers the input action of its key. Nothing else here takes clicks.
 */
UCLASS()
class UEvacGearWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** A null model keeps the last look. */
	void SetViewModel(UEvacGearViewModel* InViewModel);

	/** See FEvacEntrance::Hold. */
	void HoldEntrance(const bool bHold)
	{
		WeaponEntrance.Hold(bHold);
	}

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;

private:
	void Unbind();
	void OnKeysChanged();

	void SetUpButtons();

	/** Returns the buttons of the four places, in order. */
	TArray<UEvacPlaceButtonWidget*> GetPlaceButtons() const;

	/** Updates everything except the numbers that change nearly every frame, which RefreshVehicle and RefreshGrenade read. */
	void Refresh();

	// Parts of Refresh. They need a view model.

	/** Shows or hides the vehicle's dials and the grenade tile. */
	void RefreshBoxes();

	void RefreshWeapon();

	/** Updates everything that depends on what the hands hold: the places, the rows and the key caps. */
	void RefreshHands();

	void RefreshPlaces();

	/** Shows the button rows and hints that make sense for the item in hand and the input device. */
	void RefreshRows();

	/** Gives the key caps their actions, which come from the survivor. */
	void RefreshActions();

	void RefreshVehicle();
	void RefreshGrenade();

	void OnPlacePressed(const int32 Place);

	UFUNCTION()
	void OnReloadClicked();

	UFUNCTION()
	void OnInventoryClicked();

	UFUNCTION()
	void OnDodgeClicked();

	UFUNCTION()
	void OnCrouchClicked();

	UFUNCTION()
	void OnGrenadeClicked();

	/** Speed and fuel, while the player sits in the pickup. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> VehicleBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SpeedText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> TankBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TankText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> WeaponBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WeaponNameText;

	/** The magazine row, collapsed with a tool in hand. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> AmmoBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> AmmoText;

	/** Spare rounds after the magazine: "/ 90". */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ReserveText;

	/** "Tool", shown instead of the magazine. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> ToolLabel;

	/** The rows below the weapon's name. An empty row is collapsed, or its margins would push the vehicle's dials up. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Tiles;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Actions;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacPlaceButtonWidget> FirstPlace;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacPlaceButtonWidget> SecondPlace;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacPlaceButtonWidget> ThirdPlace;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacPlaceButtonWidget> FourthPlace;

	/** The grenade tile, visible while a grenade can be thrown. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> GrenadeBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> GrenadeButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacKeyCapWidget> GrenadeKey;

	/**
	 * The grenade icon, an image with the material M_UI_ClockWipe. Pale after a throw, it fills clockwise from twelve o'clock
	 * with the cooldown, which is the material's Percent.
	 */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> GrenadeClock;

	/** Label and button for reloading, visible with a firearm in hand. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> ReloadBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ReloadButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacKeyCapWidget> ReloadKey;

	/** Inventory, dodge and crouch. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> ActionButtons;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> InventoryButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacKeyCapWidget> InventoryKey;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> DodgeButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacKeyCapWidget> DodgeKey;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> CrouchButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacKeyCapWidget> CrouchKey;

	/** "Left Ctrl  Hold  Cursor" over the weapon buttons, for the keyboard only. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PointerHint;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PointerKey;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor TextColor = FLinearColor(0.879f, 0.855f, 0.807f, 1.f);

	/** Color of an empty magazine and an empty tank. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor DangerColor = FLinearColor(0.807f, 0.0368f, 0.0273f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FText TankFullText = INVTEXT("Full");

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FText TankEmptyText = INVTEXT("Empty");

	UPROPERTY(Transient)
	TObjectPtr<UEvacGearViewModel> ViewModel;

	/** The weapon's line slides in again on every weapon change. */
	FEvacEntrance WeaponEntrance;
	FText ShownWeapon;

	/** The numbers on screen now. Negative until first written. */
	float ShownGrenadeShare = -1.f;
	int32 ShownSpeed = INDEX_NONE;
	int32 ShownFuelPercent = INDEX_NONE;
};
