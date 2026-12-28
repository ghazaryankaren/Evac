#pragma once

#include "CoreMinimal.h"

enum class EEvacTurretGunner : uint8
{
	None,
	/** Drives and aims at once. */
	Driver,
	Passenger
};

/** Every machine works out the heat from whether the gun is firing, so it is not replicated. */
struct FEvacTurretHeat
{
	/** 0 cold, 1 overheated. */
	float Heat = 0.f;

	/** The gun reached 1 and has not cooled down enough to fire again. */
	bool bOverheated = false;

	/** Time spent overheated, s. Valid only while bOverheated is true. */
	float OverheatedFor = 0.f;
};

/** Kept apart from the component so that tests can check the gun's rules without a world. */
struct FEvacTurretRules
{
	/** A bot and a downed player do not count. */
	struct FPlayers
	{
		bool bDrives = false;
		bool bRides = false;
	};

	/** The passenger if a player, otherwise the driver. Never the bot. */
	static EEvacTurretGunner ChooseGunner(const FPlayers& Players);

	/**
	 * Aim is relative to the vehicle. YawLimit is how far the gun turns to either side of the nose, 180 for all the way around.
	 */
	static FRotator ClampAim(const FRotator& Aim, const float YawLimit, const float MinPitch, const float MaxPitch);

	/**
	 * Takes the short way if the gun turns all the way around, otherwise never crosses the angles the mount cannot reach.
	 * YawLimit as in ClampAim.
	 */
	static float GetYawBetween(const float FromYaw, const float ToYaw, const float YawLimit);

	/** Each axis turns toward Target by at most MaxDegrees. YawLimit as in ClampAim. */
	static FRotator TurnToward(const FRotator& Current, const FRotator& Target, const float MaxDegrees, const float YawLimit);

	/** Share is how far to go toward Target, 0 to 1. YawLimit as in ClampAim. */
	static FRotator EaseToward(const FRotator& Current, const FRotator& Target, const float Share, const float YawLimit);

	struct FHeatRates
	{
		/** Time of continuous fire from cold to overheated, s. 0: never overheats. */
		float OverheatSeconds = 0.f;

		/** Time from overheated to cold, s. 0: at once. */
		float CoolSeconds = 0.f;

		/** An overheated gun fires again once its heat drops to this share. */
		float CooledShare = 0.f;
	};

	/** An overheated gun cools down even if bInFiring is true. */
	static void AdvanceHeat(FEvacTurretHeat& OutHeat, const bool bInFiring, const float InDeltaSeconds, const FHeatRates& InRates);

	/**
	 * Server only. The server's heat lags the gunner's by the travel time of the report, so shots at either edge of overheating
	 * are accepted.
	 */
	static bool CanAcceptHeat(const FEvacTurretHeat& Heat, const float CooledShare);

	/**
	 * Server only. PositionSlack is how far off the aim line a hit may be at any distance: the vehicle is in a slightly different
	 * place on the gunner's machine, which up close makes a wide angle. Behind the gun, only a hit right next to it passes.
	 */
	static bool IsHitPlausible(const FVector& Pivot, const FVector& AimDirection, const FVector& HitLocation, const float Range,
		const float MaxAngleDegrees, const float PositionSlack);
};
