#pragma once

#include "CoreMinimal.h"
#include "EvacCombatTypes.generated.h"

UENUM(BlueprintType)
enum class EEvacTeam : uint8
{
	/** The players and the bot. */
	Survivors,
	Enemies
};

/** Stored in the ability's spec. The character activates the ability by pressing this input. */
UENUM()
enum class EEvacAbilityInputID : uint8
{
	None,
	/** Shared by the melee combo and the firearm trigger: the weapon in hand decides which one starts. */
	Attack,
	Aim,
	Reload,
	Grenade,
};

/** Everything besides the damage itself that decides how much of a hit gets through to the target. */
struct FEvacHitConditions
{
	/** The attacker and the target are on the same team: only OwnSideShare of the damage goes through. */
	bool bSameTeam = false;

	/** The target is at the start of a dodge: the hit does no damage. */
	bool bTargetInvulnerable = false;

	/** Damage multiplier for a target that has not noticed anyone yet. Values below 1 count as 1. */
	float UnawareMultiplier = 1.f;

	/** Share of the damage that the attacker's own team takes, 0 to 1: none from a bullet, part of it from a blast. */
	float OwnSideShare = 0.f;
};
