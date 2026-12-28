#pragma once

#include "CoreMinimal.h"
#include "UI/Common/EvacScreenWidget.h"
#include "EvacLobbyScreenWidget.generated.h"

class AEvacPlayerState;
class UEvacButtonWidget;
class UEvacHintButtonWidget;
class UEvacSurvivorCardWidget;
class UEvacSurvivorDefinition;
class UTextBlock;
class UTexture2D;
class UWidget;

/** The lobby before a match. Shows the replicated lobby state and asks the server for every change. */
UCLASS(MinimalAPI)
class UEvacLobbyScreenWidget : public UEvacScreenWidget
{
	GENERATED_BODY()

public:
	/** Focuses a survivor's card, 0 or 1. For the debug command EvacFocusCard. */
	EVAC_API void FocusCard(const int32 Index);

#if WITH_EDITOR
	/** Warns about missing pictures. */
	virtual void ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	virtual void NativeOnInitialized() override;
	virtual void SetupHints() override;
	virtual bool NativeOnHandleBackAction() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual FName GetSceneCamera() const override
	{
		return TEXT("CAM_Lobby");
	}

private:
	struct FLobbyNow
	{
		int32 Players = 0;

		/** Max number of players, one per survivor. */
		int32 Places = 0;

		/** Whether this screen's player hosts the game, and whether they are ready. */
		bool bHost = false;
		bool bReady = false;

		/** Everyone except this screen's player is ready. */
		bool bOthersReady = true;

		/** The host's port: the default one, or the next free one if that was taken. */
		int32 Port = 0;
	};

	void BindButtons();

	void OnLobbyChanged();

	/** Shows the current lobby. Leaves bLobbyChanged set until the lobby and the player's own state have arrived. */
	void Refresh();

	/** Holder is null while the survivor is free. */
	void RefreshCard(const int32 Index, const UEvacSurvivorDefinition* Survivor, const AEvacPlayerState* Holder);

	/** Holder is null while the survivor is free. */
	bool IsHeldByOwner(const AEvacPlayerState* Holder) const;

	/**
	 * While Start is disabled the focus waits on the host's own card, where Enter does no harm, then returns to Start unless the
	 * player has moved it.
	 */
	void RefreshStartButton(const FLobbyNow& Now);

	/** Keeps the focus where the player moved it while it was waiting for Start. */
	void CheckWaitingFocus();

	void RefreshReadyButton(const FLobbyNow& Now);
	void RefreshTexts(const FLobbyNow& Now);
	static FText GetStatus(const FLobbyNow& Now);

	/** Asks the server for a survivor and moves the focus to the main button. */
	void Choose(const int32 Index);

	/** Tells the server that this player is ready, or no longer is. */
	void OnReadyClicked();

	/** Asks the server to start the match. */
	void OnStartClicked();

	/** Returns a survivor's card, or null if Index is not 0 or 1. */
	UEvacSurvivorCardWidget* GetCard(const int32 Index) const;

	/** Returns the button Enter is meant for in the lobby: Start for the host, Ready for a guest. */
	UEvacButtonWidget* GetMainButton() const;

	/** Returns the card of this player's survivor, or the first one. */
	UEvacSurvivorCardWidget* GetOwnCard() const;

	void UpdateAcceptHint();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StatusText;

	/** Says above the title whether this player hosts the game or has joined one. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> EyebrowText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CountText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacSurvivorCardWidget> SurvivorCard0;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacSurvivorCardWidget> SurvivorCard1;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> StartButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> ReadyButton;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	TObjectPtr<UTexture2D> ReadyIcon;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	TObjectPtr<UTexture2D> NotReadyIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacButtonWidget> LeaveButton;

	TWeakObjectPtr<UEvacHintButtonWidget> AcceptHint;
	FText AcceptHintText;

	/** The lobby has changed since the screen last showed it. The next tick refreshes the screen, once for all the changes in a frame. */
	bool bLobbyChanged = true;

	/** The screen itself moved the focus from a disabled Start to the player's card and has to bring it back. */
	bool bFocusLeftStart = false;
};
