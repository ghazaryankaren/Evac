#pragma once

#include "CoreMinimal.h"

/** Shooting rules as plain functions, kept apart from the abilities that apply them. */
struct FEvacShotRules
{
	/**
	 * Whether a hit reported by the shooter could have come from where the server sees them. Aim may have any length.
	 *
	 * @param Range Range of the weapon. The distance the shooter may have moved while the report was in transit is added on top.
	 * @param MaxAngleDegrees Largest angle from the aim: the spread plus how far the aim may have moved while the report was in
	 * transit.
	 */
	static bool IsHitPlausible(const FVector& Eye, const FVector& Aim, const FVector& HitLocation, const float Range,
		const float MaxAngleDegrees);

	/**
	 * Whether a reported hit is close enough to the body it names. On the shooter's machine the body stands in a slightly
	 * different place, because of network latency.
	 */
	static bool IsAtTarget(const FVector& TargetLocation, const FVector& HitLocation)
	{
		return FVector::Dist(TargetLocation, HitLocation) <= TargetSlack;
	}

	/**
	 * Returns false if shots come faster than the gun can fire. Reports that the network delivers all at once are accepted,
	 * because the budget holds several shots. Also refills OutBudget at the gun's rate of fire.
	 */
	static bool TakeShot(float& OutBudget, const float InSecondsSinceLast, const float InFireInterval, const float InMaxBudget);

	/**
	 * Returns the most shots TakeShot accepts at once, after a pause or when the network delivers them in a bunch: what the gun
	 * fires in BunchSeconds, plus one.
	 */
	static float GetMaxShotBudget(const float FireInterval);

	/**
	 * Returns the seconds from a shot fired now to the next one. A shot waits for the first frame after its time, and the next one
	 * is counted from the time it was due, not from that frame, so the rate of fire does not depend on the frame rate.
	 *
	 * @param OutDueTime World time at which the shot fired now was due, s. Becomes the time of the next one.
	 */
	static float ScheduleNextShot(double& OutDueTime, const double InNow, const float InFireInterval);

	/**
	 * Whether Body stands between the shooter at From and the target at To: on the same floor and closer than Width to the line,
	 * seen from above. Bodies behind the target or behind the shooter do not count.
	 */
	static bool IsInLine(const FVector& From, const FVector& To, const FVector& Body, const float Width);

	/**
	 * Returns the right shoulder's position while a gun is held out, relative to the center of the capsule and rotated with the
	 * view: X forward, Y right. It depends on the stance alone, not on the current pose: raising the gun at a wall moves the
	 * shoulder back, so a check made from the actual shoulder would find room again, and the gun would keep going up and down.
	 *
	 * @param ViewPitch Positive is up. Looking down bends the chest forward.
	 * @param Lean -1 left, 1 right, 0 upright.
	 */
	static FVector GetHeldOutShoulder(const float ViewPitch, const bool bCrouched, const int32 Lean);

	/** Never more than the weapon fires, no matter what the report says. */
	static int32 GetPelletsToCount(const int32 Reported, const int32 WeaponPellets)
	{
		return FMath::Clamp(Reported, 0, FMath::Clamp(WeaponPellets, 1, MaxPellets));
	}

	/** Returns the half angle of the spread cone. HipSpread and AimSpread are half angles too. */
	static float GetSpreadDegrees(const bool bAiming, const float HipSpread, const float AimSpread)
	{
		return bAiming ? AimSpread : HipSpread;
	}

	/** Spare is the ammo of the weapon's type. It is ignored with bUnlimitedSpare: enemies and the bot never run out. */
	static int32 GetRoundsToReload(const int32 InMagazine, const int32 MagazineSize, const int32 Spare, const bool bUnlimitedSpare)
	{
		const int32 Lacking = FMath::Max(0, MagazineSize - InMagazine);
		return bUnlimitedSpare ? Lacking : FMath::Min(Lacking, FMath::Max(0, Spare));
	}

	/** Never above the limit, but also never less than Spare. */
	static int32 GetSpareAfterBox(const int32 Spare, const int32 BoxRounds, const int32 MaxSpare)
	{
		return FMath::Max(Spare, FMath::Min(Spare + FMath::Max(0, BoxRounds), MaxSpare));
	}

	/** Returns the rounds left in a dropped firearm after a survivor takes them as spare ammo, up to the limit. */
	static int32 GetLootLeftAfterTaking(const int32 Spare, const int32 LootRounds, const int32 MaxSpare)
	{
		const int32 Loot = FMath::Max(0, LootRounds);
		return Loot - (GetSpareAfterBox(Spare, Loot, MaxSpare) - Spare);
	}

	static void SplitLootRounds(const int32 InLootRounds, const int32 InMagazineSize, int32& OutMagazine, int32& OutSpare)
	{
		const int32 Loot = FMath::Max(0, InLootRounds);
		OutMagazine = FMath::Min(Loot, FMath::Max(0, InMagazineSize));
		OutSpare = Loot - OutMagazine;
	}

	static constexpr int32 MaxPellets = 20;

	/**
	 * How far a reported hit may be from the center of the body it names, cm: the reach of a body plus the distance it can run
	 * within the network latency.
	 */
	static constexpr float TargetSlack = 400.f;

	/**
	 * The longest stretch of reports the network may hold back and then deliver at once, s. A client whose packets arrive
	 * anywhere from 0 to 800 ms late produces bunches that long.
	 */
	static constexpr float BunchSeconds = 1.f;
};
