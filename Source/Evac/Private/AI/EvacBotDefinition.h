#pragma once

#include "CoreMinimal.h"
#include "AI/EvacAIDefinition.h"
#include "EvacBotDefinition.generated.h"

class UEvacWeaponDefinition;

/** Data of the survivors' bot, which stands in for a missing second player. */
UCLASS(BlueprintType, Const)
class UEvacBotDefinition final : public UEvacAIDefinition
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Equipped from the start. The bot uses no other weapon. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Bot")
	TObjectPtr<const UEvacWeaponDefinition> Weapon;

	/** The bot stays within this distance of the player it follows. In a fight it may go somewhat farther. */
	UPROPERTY(EditDefaultsOnly, Category = "Bot|Follow", meta = (ClampMin = "100.0"))
	float FollowDistance = 400.f;

	/**
	 * A bot farther than this from a player on foot counts as left behind. If it also stands still for CatchUpDelay and no
	 * complete path leads to the player, it is teleported to the navmesh behind them. A bot that can walk to the player is left
	 * alone: it is fighting from where it stands. 0 turns this off.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Bot|Follow", meta = (ClampMin = "0.0", Units = "cm"))
	float CatchUpDistance = 1000.f;

	/** How long a bot left behind stands still before it is teleported to the player, see CatchUpDistance. */
	UPROPERTY(EditDefaultsOnly, Category = "Bot|Follow", meta = (ClampMin = "0.0", Units = "s"))
	float CatchUpDelay = 6.f;

	/**
	 * A bot that pushes along its path for this long without making progress, with something solid ahead, sidesteps for
	 * SidestepTime and requests a new path. Paths are built for an agent narrower than the bot's capsule, so it can snag on a
	 * corner. 0 turns this off.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Bot|Path", meta = (ClampMin = "0.0", Units = "s"))
	float BlockedSidestepDelay = 1.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Bot|Path", meta = (ClampMin = "0.1", Units = "s"))
	float SidestepTime = 0.6f;

	/** The bot goes to revive a fallen teammate within this distance, cm. */
	UPROPERTY(EditDefaultsOnly, Category = "Bot|Revive", meta = (ClampMin = "0.0"))
	float ReviveRange = 3000.f;

	/**
	 * An enemy that sees the bot, or is seen by it, threatens the revive when it is within this distance of the bot or the fallen
	 * teammate, or within its own attack range if that is longer. The bot fights threats first, see FEvacReviveRules. At 0, only
	 * the attack range counts.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Bot|Revive", meta = (ClampMin = "0.0", Units = "cm"))
	float ReviveThreatDistance = 1000.f;

	/**
	 * With an enemy closer than this, the bot does not start a revive in a lull, and risks one only while it is not being hurt.
	 * If it gets hurt with an enemy this close, it calls the revive off.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Bot|Revive", meta = (ClampMin = "0.0", Units = "cm"))
	float ReviveCloseDistance = 350.f;

	/** With enemies around, the bot goes to revive once it has not been hurt for this long. */
	UPROPERTY(EditDefaultsOnly, Category = "Bot|Revive", meta = (ClampMin = "0.0", Units = "s"))
	float ReviveLullTime = 3.f;

	/** After holding back for this long, the bot goes in under fire if its health is at least ReviveRiskHealth. */
	UPROPERTY(EditDefaultsOnly, Category = "Bot|Revive", meta = (ClampMin = "0.0", Units = "s"))
	float ReviveMaxWait = 12.f;

	/** The share of its health the bot needs to go in under fire after ReviveMaxWait. */
	UPROPERTY(EditDefaultsOnly, Category = "Bot|Revive", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ReviveRiskHealth = 0.5f;

	/** A bot under fire with less than this share of its health left calls the revive off and fights. */
	UPROPERTY(EditDefaultsOnly, Category = "Bot|Revive", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ReviveAbortHealth = 0.35f;
};
