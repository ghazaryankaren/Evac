#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CheatManager.h"
#include "EvacCombatCheats.generated.h"

class UAbilitySystemComponent;

/**
 * Console commands that change the combat rules for one player. Only the server decides those, so each command is
 * BlueprintAuthorityOnly: typed on a client, it goes to the server and runs there on the server's copy of that client's
 * controller. In a packaged game that copy has no cheats of its own, so a client that gets cheats asks the server for them as
 * well.
 */
UCLASS(NotBlueprintable)
class UEvacCombatCheats final : public UCheatManagerExtension
{
	GENERATED_BODY()

public:
	/**
	 * Lets hits pass through this player's survivor, as at the start of a dodge. The engine's God cheat does nothing in this
	 * game: it only stops the engine's own damage, while a hit here is a gameplay effect.
	 */
	UFUNCTION(Exec, BlueprintAuthorityOnly)
	void EvacInvulnerable(bool bInvulnerable);

	/** Kills every enemy within Meters of this player's survivor with one hit each, so they die as in combat. */
	UFUNCTION(Exec, BlueprintAuthorityOnly)
	void EvacKillEnemies(float Meters);

protected:
	virtual void AddedToCheatManager_Implementation() override;
	virtual void RemovedFromCheatManager_Implementation() override;

private:
	/** Removes this cheat's own count of the tag. A dodge adds its own, and the tag stays until both are gone. */
	void ClearInvulnerable();

	/** The ability system that holds this cheat's count of the tag. Null while the cheat is off. */
	TWeakObjectPtr<UAbilitySystemComponent> InvulnerableSystem;
};
