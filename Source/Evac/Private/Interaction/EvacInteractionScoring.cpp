#include "Interaction/EvacInteractionScoring.h"

namespace UE::Evac::Interaction
{
	float GetAimAngle(const FVector& ViewLocation, const FVector& ViewDirection, const FVector& TargetLocation)
	{
		const FVector ToTarget = (TargetLocation - ViewLocation).GetSafeNormal();
		const FVector Forward = ViewDirection.GetSafeNormal();
		if (ToTarget.IsNearlyZero() || Forward.IsNearlyZero())
		{
			return 0.f;
		}
		const double Cos = FMath::Clamp(FVector::DotProduct(ToTarget, Forward), -1.0, 1.0);
		return static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(Cos)));
	}

	int32 ChooseTarget(const TConstArrayView<float> Angles, const int32 CurrentIndex, const float SwitchThreshold)
	{
		int32 BestIndex = INDEX_NONE;
		for (int32 Index = 0; Index < Angles.Num(); ++Index)
		{
			if (BestIndex == INDEX_NONE || Angles[Index] < Angles[BestIndex])
			{
				BestIndex = Index;
			}
		}

		if (CurrentIndex != INDEX_NONE && Angles.IsValidIndex(CurrentIndex) && BestIndex != CurrentIndex)
		{
			// Switch only for a clear winner.
			if (Angles[CurrentIndex] - Angles[BestIndex] <= SwitchThreshold)
			{
				return CurrentIndex;
			}
		}
		return BestIndex;
	}
}
