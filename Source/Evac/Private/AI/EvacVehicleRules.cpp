#include "AI/EvacVehicleRules.h"

bool FEvacVehicleRules::ShouldNotice(const float Distance, const float Range, const float Speed, const float ClosingSpeed)
{
	if (Distance > Range)
	{
		return false;
	}
	return Distance <= Near || Speed <= Catchable || ClosingSpeed > 0.f;
}

bool FEvacVehicleRules::ShouldKeepChasing(const float Distance, const float Range)
{
	// A chase goes on up to this many times the range.
	constexpr float KeepShare = 1.15f;
	return Distance <= Range * KeepShare;
}

FVector FEvacVehicleRules::GetMeetingPoint(const FVector& Runner, const float RunSpeed, const FVector& Vehicle, const FVector& Velocity,
	const float LongestLead)
{
	// Solves |Away + Way * t| = RunSpeed * t for the smallest positive t, as the quadratic equation A * t^2 + B * t + C = 0.
	const FVector Flat(1.0, 1.0, 0.0);
	const FVector Away = (Vehicle - Runner) * Flat;
	const FVector Way = Velocity * Flat;
	const double A = Way.SizeSquared() - FMath::Square(static_cast<double>(RunSpeed));
	const double B = 2.0 * (Away | Way);
	const double C = Away.SizeSquared();
	double Time = -1.0;
	if (FMath::Abs(A) < 1.0)
	{
		// Equal speeds make the equation linear.
		Time = B < 0.0 ? -C / B : -1.0;
	}
	else if (const double Root = B * B - 4.0 * A * C; Root >= 0.0)
	{
		const double First = (-B - FMath::Sqrt(Root)) / (2.0 * A);
		const double Second = (-B + FMath::Sqrt(Root)) / (2.0 * A);
		const double Sooner = FMath::Min(First, Second);
		Time = Sooner > 0.0 ? Sooner : FMath::Max(First, Second);
	}
	else if (B < 0.0)
	{
		// Too fast to intercept: take the moment when the runner comes closest to catching it.
		Time = -B / (2.0 * A);
	}
	return Time > 0.0 ? Vehicle + Way * FMath::Min(Time, static_cast<double>(LongestLead)) : Vehicle;
}
