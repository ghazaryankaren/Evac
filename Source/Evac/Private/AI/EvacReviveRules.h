#pragma once

#include "CoreMinimal.h"

class UEvacBotDefinition;

enum class EEvacReviveChoice : uint8
{
	/** An enemy would attack the bot on the way or during the revive, so the bot fights first. */
	Fight,
	/** No enemy is near, so the bot goes to revive. */
	Lift,
	/** Enemies are near, but nobody has hurt the bot for a while. */
	LiftInLull,
	/** Enemies are still attacking, but the bot has waited long enough and has the health to try. */
	LiftAtRisk,
};

/** Everything the bot's choice to revive or fight depends on. */
struct FEvacReviveSituation
{
	/** The last choice, which the bot is acting on now. */
	EEvacReviveChoice Doing = EEvacReviveChoice::Fight;

	/** The bot's health, 0 to 1. */
	float HealthShare = 1.f;

	/** How many enemies would attack the bot on the way or during the revive. */
	int32 Threats = 0;

	/** Distance from the nearest threat to the bot or to the fallen teammate, whichever is less. */
	float NearestThreat = UE_BIG_NUMBER;

	float SinceThreat = UE_BIG_NUMBER;
	float SinceHurt = UE_BIG_NUMBER;

	/** How long the bot has held back because of the threats. */
	float HeldBack = 0.f;

	/** The bot is already holding the revive. */
	bool bLifting = false;

	float LiftLeft = 0.f;
};

/**
 * If both survivors fall, the game goes back to the checkpoint, so a bot that falls while reviving its player is worse than one
 * that waits. Kept apart from the controller so that tests can check it without a world.
 */
struct FEvacReviveRules
{
	/** Keeps the current choice if Bot is null. */
	static EEvacReviveChoice Choose(const FEvacReviveSituation& Now, const UEvacBotDefinition* Bot);

	/** A hit this recent means the bot is under fire. Longer than the enemies' pauses between bursts and swings. */
	static constexpr float UnderFireTime = 1.5f;

	/** The last threat has to be gone for this long, so an enemy that only hides for a moment still counts. */
	static constexpr float ClearTime = 1.f;

	/** With this little of the revive left, the bot finishes it no matter what. */
	static constexpr float FinishTime = 0.7f;
};
