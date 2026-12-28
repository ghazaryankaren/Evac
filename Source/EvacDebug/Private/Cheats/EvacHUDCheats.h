#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CheatManager.h"
#include "EvacHUDCheats.generated.h"

class AEvacHUD;

/** Console commands that open the in-game menus for tests, and one that hides the interface for recording footage. */
UCLASS(NotBlueprintable)
class UEvacHUDCheats final : public UCheatManagerExtension
{
	GENERATED_BODY()

public:
	/**
	 * Shows or hides everything that the game draws over the scene: the HUD with its markers and crosshair, the prompts and the
	 * lean hints. The menus stay. Lasts until the next map, because these widgets belong to the player, not to the survivor.
	 */
	UFUNCTION(Exec)
	void EvacShowHUD(bool bShow);

	/** Opens or closes the in-game menu, as its key does. */
	UFUNCTION(Exec)
	void EvacPauseMenu();

	/** Opens or closes the inventory, as its key does. */
	UFUNCTION(Exec)
	void EvacInventory();

	/** Opens the settings over the game, as from the in-game menu. */
	UFUNCTION(Exec)
	void EvacPauseSettings();

	/** Shows the results screen with the numbers of the reference picture, with the bot or with two players. */
	UFUNCTION(Exec)
	void EvacFakeResults(bool bWithBot);

private:
	/** Null before the match has a HUD. In that case the log names the command. */
	AEvacHUD* FindHUD(const TCHAR* Command) const;
};
