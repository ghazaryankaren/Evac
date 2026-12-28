#pragma once

#include "CoreMinimal.h"
#include "Equipment/EvacInventory.h"
#include "UI/Common/EvacScreenWidget.h"
#include "EvacInventoryScreenWidget.generated.h"

class APlayerController;
class UEvacButtonWidget;
class UEvacEquipmentComponent;
class UEvacHintButtonWidget;
class UEvacInventoryCardWidget;
class UEvacSurvivorDefinition;
class UEvacWeaponDefinition;
class UImage;
class UTextBlock;
class UTexture2D;
class UWidget;

/**
 * The inventory panel. It decides nothing: it shows what UEvacEquipmentComponent has and asks it for every change. Only the
 * movement keys reach the game behind it. It closes by itself when the survivor can no longer use it.
 */
UCLASS()
class UEvacInventoryScreenWidget : public UEvacScreenWidget
{
	GENERATED_BODY()

public:
	/** Returns whether the player's survivor can use the panel: on foot, not down, and the match is on. */
	static bool CanShow(const APlayerController* Player);

#if WITH_EDITOR
	/** Warns about missing pictures. */
	virtual void ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	virtual void NativeOnInitialized() override;
	virtual void SetupHints() override;
	virtual void NativeOnActivated() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	/** Returns the card of a place, or null if there is no such place. */
	UEvacInventoryCardWidget* GetCard(const int32 Place) const;

	/** Returns the equipment of the player's survivor, or null in a vehicle. */
	UEvacEquipmentComponent* GetEquipment() const;

	/** Returns the definition of the player's survivor, or null in a vehicle. */
	const UEvacSurvivorDefinition* GetSurvivorDefinition() const;

	/** Returns whether the key opens and closes this panel. */
	bool IsOwnKey(const FKey& Key) const;

	/** Returns whether this is a keyboard movement key. Only those go on to the game. */
	bool IsWalkingKey(const FKey& Key) const;

	bool IsBackKey(const FKey& Key) const;

	/** Handles a press on a place. A weapon being moved goes there; otherwise the place's weapon is taken in hand or put away. */
	void PressPlace(const int32 Place);

	void OnHandClicked();
	void OnSwapClicked();
	void OnDropClicked();

	void Refresh();
	void RefreshItem(const FEvacInventory& Now);
	void MoveItem(const float InDeltaTime);
	void RefreshButtons(const FEvacInventory& Now);

	/** Returns the time left of the grenade's cooldown, s, or INDEX_NONE without a grenade. */
	int32 GetGrenadeSeconds() const;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacInventoryCardWidget> Card0;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacInventoryCardWidget> Card1;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacInventoryCardWidget> Card2;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacInventoryCardWidget> Card3;

	/** Takes the current place's weapon in hand or puts it away. Its label says which. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> HandButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> DropButton;

	/** One line for each ammo type that a carried firearm uses. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> AmmoText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> GrenadeText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> HelpText;

	// Close-up of the current place's weapon.

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> EyebrowText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> ItemImage;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> KindText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ItemNameText;

	/** Place number: "EV / 01". */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SerialText;

	/** Magazine and spare rounds, hidden for a tool. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> LoadedBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> LoadedText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SpareText;

	/** Where the weapon is: "In hand", "Quick slot 02". HelpText replaces it while a weapon is being moved. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> StateBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StateText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> StateIcon;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	TObjectPtr<UTexture2D> InHandIcon;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	TObjectPtr<UTexture2D> InPlaceIcon;

	/** Starts moving the current place's weapon, or cancels the move. X on the keyboard and on the gamepad do the same. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> SwapButton;

	/** The gauge around the picture. It opens whenever a different weapon is shown. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> ScopeImage;

	TWeakObjectPtr<UEvacHintButtonWidget> AcceptHint;

	/** Width of SwapButton in the widget blueprint, 0 until it has been read. */
	float SwapWidth = 0.f;

	/** Time since the picture appeared, s, and the weapon it shows. */
	float ItemTime = 0.f;
	TWeakObjectPtr<const UEvacWeaponDefinition> ItemShown;

	/** The place the buttons act on: the last one focused or pressed. */
	int32 CurrentPlace = 0;

	/** The place whose weapon is being moved, or INDEX_NONE. */
	int32 MovingPlace = INDEX_NONE;

	/** The panel's own key was pressed here. The panel closes when the key is released, so a held key does not reopen it. */
	bool bClosesOnRelease = false;

	/** What the widgets show now, so they are written only after a change. */
	UPROPERTY(Transient)
	FEvacInventory Shown;

	int32 ShownCurrent = INDEX_NONE;
	int32 ShownMoving = INDEX_NONE;
	int32 ShownGrenade = INDEX_NONE;
	bool bShownHandActs = false;
	bool bShownOnce = false;
};
