#include "Animation/EvacAnimTypes.h"

#include "Animation/AnimSequence.h"
#include "PoseSearch/PoseSearchDatabase.h"

UAnimSequence* FEvacCardinalAnimations::Get(const EEvacCardinalDirection Direction) const
{
	switch (Direction)
	{
	case EEvacCardinalDirection::Forward:
		return Forward;
	case EEvacCardinalDirection::Right:
		return Right;
	case EEvacCardinalDirection::Backward:
		return Backward;
	case EEvacCardinalDirection::Left:
		return Left;
	default:
		break;
	}
	return Forward;
}

namespace UE::Evac::Anim
{
	float GetCardinalAngle(const EEvacCardinalDirection Direction)
	{
		switch (Direction)
		{
		case EEvacCardinalDirection::Forward:
			return 0.f;
		case EEvacCardinalDirection::Right:
			return 90.f;
		case EEvacCardinalDirection::Backward:
			return 180.f;
		case EEvacCardinalDirection::Left:
			return -90.f;
		default:
			break;
		}
		return 0.f;
	}

	EEvacCardinalDirection GetOppositeDirection(const EEvacCardinalDirection Direction)
	{
		switch (Direction)
		{
		case EEvacCardinalDirection::Forward:
			return EEvacCardinalDirection::Backward;
		case EEvacCardinalDirection::Right:
			return EEvacCardinalDirection::Left;
		case EEvacCardinalDirection::Backward:
			return EEvacCardinalDirection::Forward;
		case EEvacCardinalDirection::Left:
			return EEvacCardinalDirection::Right;
		default:
			break;
		}
		return Direction;
	}

	EEvacCardinalDirection SelectCardinalDirection(const float Angle, const float DeadZone, const EEvacCardinalDirection Current,
		const bool bKeepCurrent)
	{
		constexpr float HalfSector = 45.f;
		constexpr float Sector = 90.f;
		if (bKeepCurrent)
		{
			const float DistanceFromCurrent = FMath::Abs(FMath::FindDeltaAngleDegrees(GetCardinalAngle(Current), Angle));
			if (DistanceFromCurrent <= HalfSector + DeadZone)
			{
				return Current;
			}
		}

		const int32 Quarter = FMath::RoundToInt(FRotator::NormalizeAxis(Angle) / Sector);
		switch (Quarter)
		{
		case 0:
			return EEvacCardinalDirection::Forward;
		case 1:
			return EEvacCardinalDirection::Right;
		case -1:
			return EEvacCardinalDirection::Left;
		default:
			return EEvacCardinalDirection::Backward;
		}
	}
}

float FEvacMotionClips::GetSpeedToward(const float Angle) const
{
	// The speed changes linearly between these angles from forward, degrees.
	constexpr float ForwardUntil = 45.f;
	constexpr float Sideways = 90.f;
	constexpr float BackwardFrom = 135.f;
	const float Side = SideSpeed > 0.f ? SideSpeed : Speed;
	const float Back = BackSpeed > 0.f ? BackSpeed : Speed;
	const float Away = FMath::Abs(FRotator::NormalizeAxis(Angle));
	if (Away <= Sideways)
	{
		return FMath::GetMappedRangeValueClamped(FVector2f(ForwardUntil, Sideways), FVector2f(Speed, Side), Away);
	}
	return FMath::GetMappedRangeValueClamped(FVector2f(Sideways, BackwardFrom), FVector2f(Side, Back), Away);
}

const FEvacMotionClips& FEvacMotionSet::Pick(const float IntendedSpeed, const bool bCrouched) const
{
	if (bCrouched && IsValid(Crouch.Database))
	{
		return Crouch;
	}
	if (IntendedSpeed >= SprintFrom && IsValid(Sprint.Database))
	{
		return Sprint;
	}
	const bool bRuns = IntendedSpeed >= RunFrom && IsValid(Run.Database);
	return bRuns ? Run : Walk;
}
