#include "Combat/EvacShotRules.h"

FVector FEvacShotRules::GetHeldOutShoulder(const float ViewPitch, const bool bCrouched, const int32 Lean)
{
	// Shoulder offset when looking level, standing and upright, cm.
	constexpr float Ahead = -19.f;
	constexpr float Right = 9.f;
	constexpr float Up = 50.f;
	// Shift per degree of looking down and up, cm.
	constexpr float AheadPerDegreeDown = 0.27f;
	constexpr float BackPerDegreeUp = 0.09f;
	// When crouched: extra distance back, and the height used instead of Up, cm.
	constexpr float CrouchedBack = 10.f;
	constexpr float CrouchedUp = 28.f;
	// How far a lean moves the shoulder sideways, cm.
	constexpr float LeanReach = 36.f;

	const float Pitch = FRotator::NormalizeAxis(ViewPitch);
	const float Bend = Pitch < 0.f ? -Pitch * AheadPerDegreeDown : -Pitch * BackPerDegreeUp;
	const float Back = bCrouched ? CrouchedBack : 0.f;
	const float Height = bCrouched ? CrouchedUp : Up;
	return FVector(Ahead + Bend - Back, Right + Lean * LeanReach, Height);
}

bool FEvacShotRules::IsInLine(const FVector& From, const FVector& To, const FVector& Body, const float Width)
{
	// A height difference above this means another floor, cm.
	constexpr double FloorHeight = 180.0;
	const FVector Way = (To - From) * FVector(1.0, 1.0, 0.0);
	const double Length = Way.Size();
	if (Length < 1.0)
	{
		return false;
	}
	const FVector ToBody = (Body - From) * FVector(1.0, 1.0, 0.0);
	const double Along = (ToBody | Way) / Length;
	if (Along <= 0.0 || Along >= Length)
	{
		return false;
	}
	const double HeightThere = FMath::Lerp(From.Z, To.Z, Along / Length);
	const double Aside = (ToBody - Way * (Along / Length)).Size();
	return Aside < Width && FMath::Abs(Body.Z - HeightThere) < FloorHeight;
}

bool FEvacShotRules::IsHitPlausible(const FVector& Eye, const FVector& Aim, const FVector& HitLocation, const float Range,
	const float MaxAngleDegrees)
{
	// How far the shooter may have moved while the report traveled to the server, cm.
	constexpr float RangeSlack = 150.f;
	const FVector ToHit = HitLocation - Eye;
	const float Distance = ToHit.Size();
	if (Distance > Range + RangeSlack)
	{
		return false;
	}
	// At close range the direction says little: the shooter aims through a camera behind the shoulder, so a near target is at a
	// wide angle from the eye even when the shot was accurate. The angle is not checked below this distance, cm.
	constexpr float CloseRange = 300.f;
	if (Distance < CloseRange)
	{
		return true;
	}
	const float CosAngle = FVector::DotProduct(ToHit / Distance, Aim.GetSafeNormal());
	return CosAngle >= FMath::Cos(FMath::DegreesToRadians(MaxAngleDegrees));
}

namespace EvacShotRules
{
	/** Prevents division by zero, s. */
	constexpr float ShortestInterval = 0.01f;
}

float FEvacShotRules::GetMaxShotBudget(const float FireInterval)
{
	return BunchSeconds / FMath::Max(FireInterval, EvacShotRules::ShortestInterval) + 1.f;
}

bool FEvacShotRules::TakeShot(float& OutBudget, const float InSecondsSinceLast, const float InFireInterval, const float InMaxBudget)
{
	// The budget refills this much faster than the gun fires, so that a small drift between the two clocks never starves it.
	constexpr float RateSlack = 1.1f;
	const float Interval = FMath::Max(InFireInterval, EvacShotRules::ShortestInterval);
	const float Refill = FMath::Max(InSecondsSinceLast, 0.f) * RateSlack / Interval;
	OutBudget = FMath::Min(InMaxBudget, OutBudget + Refill);
	if (OutBudget < 1.f)
	{
		return false;
	}
	OutBudget -= 1.f;
	return true;
}

float FEvacShotRules::ScheduleNextShot(double& OutDueTime, const double InNow, const float InFireInterval)
{
	const float Interval = FMath::Max(InFireInterval, EvacShotRules::ShortestInterval);
	OutDueTime = FMath::Max(OutDueTime + Interval, InNow);
	return FMath::Max(static_cast<float>(OutDueTime - InNow), EvacShotRules::ShortestInterval);
}
