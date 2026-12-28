#include "Vehicle/EvacTurretRules.h"

namespace EvacTurretRules
{
	/** From this yaw limit up, the mount turns all the way around, degrees. */
	constexpr float FullTurn = 179.5f;

	/** A shot reported within this time after the server's gun overheated was fired before the gunner's did, s. */
	constexpr float OverheatGrace = 0.5f;

	/** The gunner's gun cools down first, so a shot is accepted this much above CooledShare. */
	constexpr float CooledSlack = 0.1f;

	/** Beside or behind the gun, a hit is accepted within this share of the position slack. */
	constexpr double BesideShare = 0.5;
}

EEvacTurretGunner FEvacTurretRules::ChooseGunner(const FPlayers& Players)
{
	if (Players.bRides)
	{
		return EEvacTurretGunner::Passenger;
	}
	return Players.bDrives ? EEvacTurretGunner::Driver : EEvacTurretGunner::None;
}

FRotator FEvacTurretRules::ClampAim(const FRotator& Aim, const float YawLimit, const float MinPitch, const float MaxPitch)
{
	const float Yaw = FRotator::NormalizeAxis(Aim.Yaw);
	const float Pitch = FMath::Clamp(FRotator::NormalizeAxis(Aim.Pitch), MinPitch, MaxPitch);
	return FRotator(Pitch, YawLimit >= EvacTurretRules::FullTurn ? Yaw : FMath::Clamp(Yaw, -YawLimit, YawLimit), 0.f);
}

float FEvacTurretRules::GetYawBetween(const float FromYaw, const float ToYaw, const float YawLimit)
{
	const float From = FRotator::NormalizeAxis(FromYaw);
	const float To = FRotator::NormalizeAxis(ToYaw);
	return YawLimit >= EvacTurretRules::FullTurn ? FMath::FindDeltaAngleDegrees(From, To) : To - From;
}

FRotator FEvacTurretRules::TurnToward(const FRotator& Current, const FRotator& Target, const float MaxDegrees, const float YawLimit)
{
	const float Step = FMath::Max(MaxDegrees, 0.f);
	const float Yaw = GetYawBetween(Current.Yaw, Target.Yaw, YawLimit);
	const float Pitch = FMath::FindDeltaAngleDegrees(Current.Pitch, Target.Pitch);
	return FRotator(FRotator::NormalizeAxis(Current.Pitch + FMath::Clamp(Pitch, -Step, Step)),
		FRotator::NormalizeAxis(Current.Yaw + FMath::Clamp(Yaw, -Step, Step)), 0.f);
}

FRotator FEvacTurretRules::EaseToward(const FRotator& Current, const FRotator& Target, const float Share, const float YawLimit)
{
	const float Part = FMath::Clamp(Share, 0.f, 1.f);
	const float Yaw = GetYawBetween(Current.Yaw, Target.Yaw, YawLimit);
	const float Pitch = FMath::FindDeltaAngleDegrees(Current.Pitch, Target.Pitch);
	return FRotator(FRotator::NormalizeAxis(Current.Pitch + Pitch * Part), FRotator::NormalizeAxis(Current.Yaw + Yaw * Part), 0.f);
}

void FEvacTurretRules::AdvanceHeat(FEvacTurretHeat& OutHeat, const bool bInFiring, const float InDeltaSeconds, const FHeatRates& InRates)
{
	if (bInFiring && !OutHeat.bOverheated)
	{
		OutHeat.Heat = InRates.OverheatSeconds > 0.f ? OutHeat.Heat + InDeltaSeconds / InRates.OverheatSeconds : 0.f;
		if (OutHeat.Heat >= 1.f)
		{
			OutHeat.Heat = 1.f;
			OutHeat.bOverheated = true;
			OutHeat.OverheatedFor = 0.f;
		}
		return;
	}
	OutHeat.Heat = InRates.CoolSeconds > 0.f ? FMath::Max(0.f, OutHeat.Heat - InDeltaSeconds / InRates.CoolSeconds) : 0.f;
	if (OutHeat.bOverheated)
	{
		OutHeat.OverheatedFor += InDeltaSeconds;
		if (OutHeat.Heat <= InRates.CooledShare)
		{
			OutHeat.bOverheated = false;
			OutHeat.OverheatedFor = 0.f;
		}
	}
}

bool FEvacTurretRules::CanAcceptHeat(const FEvacTurretHeat& Heat, const float CooledShare)
{
	return !Heat.bOverheated
		|| Heat.OverheatedFor <= EvacTurretRules::OverheatGrace
		|| Heat.Heat <= CooledShare + EvacTurretRules::CooledSlack;
}

bool FEvacTurretRules::IsHitPlausible(const FVector& Pivot, const FVector& AimDirection, const FVector& HitLocation, const float Range,
	const float MaxAngleDegrees, const float PositionSlack)
{
	const FVector ToHit = HitLocation - Pivot;
	const double Distance = ToHit.Size();
	if (Distance > Range + PositionSlack)
	{
		return false;
	}
	const double Along = FVector::DotProduct(ToHit, AimDirection.GetSafeNormal());
	if (Along <= 0.0)
	{
		// Behind the gun or at the pivot, only a hit right next to it passes.
		return Distance <= PositionSlack * EvacTurretRules::BesideShare;
	}
	if (Along >= Distance * FMath::Cos(FMath::DegreesToRadians(MaxAngleDegrees)))
	{
		return true;
	}
	return FMath::Sqrt(FMath::Max(0.0, Distance * Distance - Along * Along)) <= PositionSlack;
}
