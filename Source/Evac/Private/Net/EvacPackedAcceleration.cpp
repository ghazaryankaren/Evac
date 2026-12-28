#include "Net/EvacPackedAcceleration.h"

namespace EvacPackedAcceleration
{
	/** The ranges of the three bytes. */
	constexpr double StepsPerTurn = 256.0;
	constexpr int32 MaxStrength = 255;
	constexpr int32 MaxVertical = 127;

	/** Wraps a heading step to 0-255. */
	constexpr int32 StepMask = 0xFF;
}

FEvacPackedAcceleration FEvacPackedAcceleration::Pack(const FVector& Acceleration, const float MaxAcceleration)
{
	using namespace EvacPackedAcceleration;

	FEvacPackedAcceleration Result;
	if (MaxAcceleration <= UE_KINDA_SMALL_NUMBER)
	{
		return Result;
	}

	const double Length2D = FVector2D(Acceleration.X, Acceleration.Y).Size();
	Result.Strength = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Length2D / MaxAcceleration * MaxStrength), 0, MaxStrength));

	if (Result.Strength > 0)
	{
		// Atan2 gives -pi to pi, so a step may be negative; wrapped, -1 becomes 255.
		const double Turns = FMath::Atan2(Acceleration.Y, Acceleration.X) / UE_DOUBLE_TWO_PI;
		Result.Heading = static_cast<uint8>(FMath::RoundToInt(Turns * StepsPerTurn) & StepMask);
	}

	const int32 Vertical = FMath::RoundToInt(Acceleration.Z / MaxAcceleration * MaxVertical);
	Result.Vertical = static_cast<int8>(FMath::Clamp(Vertical, -MaxVertical, MaxVertical));
	return Result;
}

FVector FEvacPackedAcceleration::Unpack(const float MaxAcceleration) const
{
	using namespace EvacPackedAcceleration;

	const double Length2D = static_cast<double>(Strength) / MaxStrength * MaxAcceleration;
	const double Angle = Heading / StepsPerTurn * UE_DOUBLE_TWO_PI;

	double SinAngle = 0.0;
	double CosAngle = 0.0;
	FMath::SinCos(&SinAngle, &CosAngle, Angle);

	return FVector(CosAngle * Length2D, SinAngle * Length2D, static_cast<double>(Vertical) / MaxVertical * MaxAcceleration);
}
