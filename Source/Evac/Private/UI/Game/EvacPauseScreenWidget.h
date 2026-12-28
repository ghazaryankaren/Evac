#pragma once

#include "CoreMinimal.h"
#include "UI/Common/EvacScreenWidget.h"
#include "EvacPauseScreenWidget.generated.h"

class UEvacButtonWidget;
class UTextBlock;
class UWidget;

/**
 * The menu over the game. With a second player the game keeps running behind it. When the player is alone with the bot, it is
 * paused. AEvacHUD decides that (UpdateMenuPause), and the screen only calls it and shows the result.
 */
UCLASS()
class UEvacPauseScreenWidget : public UEvacScreenWidget
{
	GENERATED_BODY()

public:
	UEvacPauseScreenWidget();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;
	virtual void SetupHints() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

private:
	void BindButtons();

	/** Says below the title whether the game is paused or running, which can change while the menu is open. */
	void RefreshNote();

	/** With a second player the game goes on behind the menu, so the survivor may go down or get up. */
	void RefreshInventoryButton();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> ResumeButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> SettingsButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> LeaveButton;

	/** Closes this menu and opens the inventory. Enabled only while the survivor can use it. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> InventoryButton;

	/** The close button in the corner, for the mouse. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> CloseButton;

	/** The line below the title. Found by name, because it is not a variable in the widget blueprint. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NoteText;

	/** Whether the note says the game is paused, and whether it has been written at all. */
	bool bNoteStands = false;
	bool bNoteSet = false;

	/** Open the inventory once this screen is gone. */
	bool bOpensInventory = false;
};
