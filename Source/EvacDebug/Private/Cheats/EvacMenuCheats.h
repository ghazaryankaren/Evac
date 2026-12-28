#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/CheatManager.h"
#include "EvacMenuCheats.generated.h"

class AEvacLobbyPlayerController;
class UEvacSessionSubsystem;
class UEvacMainMenuScreenWidget;
class UEvacRootLayoutWidget;

/**
 * Console commands that press the buttons of the main menu and the lobby for tests, and put them into states that are hard to
 * reach by hand. Each one calls the same game function as its button.
 */
UCLASS(NotBlueprintable)
class UEvacMenuCheats final : public UCheatManagerExtension
{
	GENERATED_BODY()

public:
	UFUNCTION(Exec)
	void EvacHost();

	UFUNCTION(Exec)
	void EvacJoin(const FString& Address);

	/** Joins the first game found on the local network. If there is none, searches again a few times. */
	UFUNCTION(Exec)
	void EvacJoinLan();

	UFUNCTION(Exec)
	void EvacOpenJoin();

	UFUNCTION(Exec)
	void EvacOpenSettings();

	/**
	 * Fills the join screen with fake games, which cannot be joined. 0 shows that nothing was found, 1 or 2 shows that many
	 * games. They stay until the next EvacFakeGames, even after the screen's own search ends. Below 0 it only stops showing fake
	 * games, and the screen goes on with its own 5 s search.
	 */
	UFUNCTION(Exec)
	void EvacFakeGames(int32 Count);

	UFUNCTION(Exec)
	void EvacJoiningToast();

	/** Shows the lost connection message. */
	UFUNCTION(Exec)
	void EvacConnectionLost();

	/** Makes the hints show gamepad buttons, as after a press on a gamepad. */
	UFUNCTION(Exec)
	void EvacGamepadHints();

	UFUNCTION(Exec)
	void EvacFocusName();

	/** Sets the player's name for this run only, because two players on one computer share one settings file. */
	UFUNCTION(Exec)
	void EvacName(const FString& Name);

	/** Requests a survivor by index in the lobby's list. */
	UFUNCTION(Exec)
	void EvacPick(int32 Index);

	UFUNCTION(Exec)
	void EvacReady(bool bReady);

	UFUNCTION(Exec)
	void EvacStart();

	/** Returns to the main menu, from the lobby or from the match. */
	UFUNCTION(Exec)
	void EvacLeave();

	/** Moves the focus to a survivor's card in the lobby, 0 or 1. */
	UFUNCTION(Exec)
	void EvacFocusCard(int32 Index);

protected:
	virtual void RemovedFromCheatManager_Implementation() override;

private:
	/** Returns this player's lobby controller. Null on another map, in which case the log names the command. */
	AEvacLobbyPlayerController* FindLobbyPlayer(const TCHAR* Command) const;

	/** Returns the main menu if it is the active screen. Null otherwise, in which case the log names the command. */
	UEvacMainMenuScreenWidget* FindMainMenu(const TCHAR* Command) const;

	/** Returns the menu layout. Null during a match. */
	const UEvacRootLayoutWidget* GetLayout() const;

	UEvacSessionSubsystem* GetSessions() const;

	/** Starts a search for EvacJoinLan. */
	void LookForLanGames();

	/** Joins the first game found by EvacJoinLan's search, or schedules another search. */
	void OnLanGamesFound();

	/** Puts the fake games back when a real search has replaced them. */
	void OnGamesFoundWhileFaking();

	void ShowFakeGames();

	/** For EvacJoinLan: how many searches have found nothing, and the timer for the next one. */
	int32 LanTries = 0;
	FTimerHandle LanTimerHandle;
	FDelegateHandle LanGamesFoundHandle;

	/** For EvacFakeGames: how many fake games the join screen shows. */
	int32 FakeGameCount = 0;
	FDelegateHandle FakeGamesFoundHandle;

	/** True while the fake games are being reported, so that the report is not mistaken for a real search. */
	bool bShowingFakeGames = false;
};
