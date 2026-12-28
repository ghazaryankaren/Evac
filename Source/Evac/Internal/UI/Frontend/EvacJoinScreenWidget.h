#pragma once

#include "CoreMinimal.h"
#include "UI/Common/EvacScreenWidget.h"
#include "EvacJoinScreenWidget.generated.h"

class UEditableTextBox;
class UEvacButtonWidget;
class UEvacGameEntryWidget;
class UEvacToastWidget;
class UTextBlock;
class UVerticalBox;
class UWidget;
struct FEvacFoundGame;
enum class EEvacMessageKind : uint8;

/** Searches for games when it opens and on Refresh. UEvacSessionSubsystem does the searching and joining. */
UCLASS(MinimalAPI)
class UEvacJoinScreenWidget : public UEvacScreenWidget
{
	GENERATED_BODY()

public:
	void ShowMessage(const FText& Message, const EEvacMessageKind Kind);

	/** Tells the player that joining has started. */
	EVAC_API void ShowJoining();

protected:
	virtual void NativeOnInitialized() override;
	virtual void SetupHints() override;
	virtual void NativeOnActivated() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;
	virtual void NativeDestruct() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

	/** Cancels a join in progress and keeps the screen open with the typed address. Otherwise closes the screen. */
	virtual bool NativeOnHandleBackAction() override;

	/** Goes back on Esc before the address field consumes it, and notes that the player is using the keys. */
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FName GetSceneCamera() const override
	{
		return TEXT("CAM_Join");
	}

	/** Returns the Join button: the screen opens in the address field, and a click elsewhere must not lead back into it. */
	virtual UWidget* GetFocusAfterClickAway() const override;

private:
	void BindButtons();

	void OnJoinAddressClicked();
	void OnRefreshClicked();
	void OnGamesFound();

	/** Index is the game's index in the found games. Returns null without GameEntryClass. */
	UEvacGameEntryWidget* AddGameEntry(const int32 Index, const FEvacFoundGame& Game);

	/** Shows the session subsystem's message if this screen is on top. */
	void OnMenuMessage();

	/** Moves the focus to Join after Enter, so that a second Enter joins. */
	UFUNCTION()
	void OnAddressCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEditableTextBox> AddressBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> JoinAddressButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> GamesStatus;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UVerticalBox> GamesBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> RefreshButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacToastWidget> MessageToast;

	/** Widget class of a list row. Without one, the found games are not shown. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	TSubclassOf<UEvacGameEntryWidget> GameEntryClass;

	/** The player has used the keys since the screen opened, so the end of a search leaves the focus alone. */
	bool bFocusTouched = false;

	/** The hints are set up for a join in progress: the back key says Cancel. */
	bool bJoining = false;
};
