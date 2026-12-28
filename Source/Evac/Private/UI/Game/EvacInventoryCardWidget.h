#pragma once

#include "CoreMinimal.h"
#include "UI/Common/EvacButtonWidget.h"
#include "EvacInventoryCardWidget.generated.h"

class UEvacWeaponDefinition;
class UImage;
class UTextBlock;
class UWidget;

/** One place in the inventory panel. A button, because pressing it selects the place. The panel fills it in. */
UCLASS()
class UEvacInventoryCardWidget : public UEvacButtonWidget
{
	GENERATED_BODY()

public:
	struct FMarks
	{
		bool bInHand = false;

		/** The panel's buttons act on this place. */
		bool bCurrent = false;

		/** The weapon is being moved: the next place pressed is where it goes. */
		bool bMoving = false;
	};

	/** Place is an index into FEvacInventory. A null Weapon is an empty place. Magazine counts only for a firearm. */
	void SetPlace(const int32 Place, const UEvacWeaponDefinition* Weapon, const int32 Magazine, const FMarks& Marks);

protected:
	virtual void OnLookChanged(const bool bShowFocus) override;

private:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PlaceText;

	/** The weapon's HUDIcon, hidden for an empty place. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> WeaponIcon;

	/** "23 / 30"; empty for a tool. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MagazineText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> HandMark;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> MoveMark;

	/** Visible while the panel's buttons act on this place, even after the focus has moved down to them. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> CurrentMark;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor MovingColor = FLinearColor(0.361f, 0.0409f, 0.007f, 1.f);
};
