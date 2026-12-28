#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EvacPlaceButtonWidget.generated.h"

class UButton;
class UEvacKeyCapWidget;
class UEvacWeaponDefinition;
class UImage;
class UInputAction;
class UWidget;

/** The button of one weapon place, see FEvacInventory. Takes the weapon in hand or puts it away. */
UCLASS(meta = (DisableNativeTick))
class UEvacPlaceButtonWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** A null weapon hides the button. */
	void SetWeapon(const UEvacWeaponDefinition* Weapon, const bool bInHand);

	/** The action whose key the button shows. */
	void SetAction(const UInputAction* Action);

	FSimpleDelegate OnPressed;

protected:
	virtual void NativeOnInitialized() override;

private:
	UFUNCTION()
	void OnButtonClicked();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Button;

	/** Highlight of the weapon in hand. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Mark;

	/** The weapon's HUDIcon, dimmed while the weapon is not in hand. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Icon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacKeyCapWidget> Key;
};
