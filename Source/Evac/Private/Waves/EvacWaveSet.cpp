#include "Waves/EvacWaveSet.h"

#include "AI/EvacEnemyDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "EvacWaves"

int32 FEvacWaveRules::CountEnemies(const FEvacWave& Wave)
{
	int32 Count = 0;
	for (const FEvacWaveGroup& Group : Wave.Groups)
	{
		Count += IsValid(Group.Enemy) ? FMath::Max(Group.Count, 0) : 0;
	}
	return Count;
}

TArray<int32> FEvacWaveRules::SplitAcrossPoints(const int32 Count, const int32 Points)
{
	TArray<int32> Shares;
	if (Points <= 0)
	{
		return Shares;
	}
	const int32 Total = FMath::Max(Count, 0);
	Shares.Init(Total / Points, Points);
	for (int32 Index = 0; Index < Total % Points; ++Index)
	{
		++Shares[Index];
	}
	return Shares;
}

void FEvacWaveRules::SortSpots(TArray<FSpot>& OutSpots, const float InMinPlayerDistance)
{
	// Lower groups are tried first: 0 is unseen and far enough from the players, 1 is unseen but close to one, 2 is visible.
	const auto GetGroup = [InMinPlayerDistance](const FSpot& Spot) -> int32
	{
		if (Spot.bSeen)
		{
			return 2;
		}
		return Spot.PlayerDistance < InMinPlayerDistance ? 1 : 0;
	};
	// Whether A is tried before B: first by group, then the closest to the point in group 0 and the farthest from the players in
	// the others.
	OutSpots.StableSort([&GetGroup](const FSpot& A, const FSpot& B) -> bool
	{
		const int32 GroupA = GetGroup(A);
		const int32 GroupB = GetGroup(B);
		if (GroupA != GroupB)
		{
			return GroupA < GroupB;
		}
		return GroupA == 0 ? A.PointDistance < B.PointDistance : A.PlayerDistance > B.PlayerDistance;
	});
}

#if WITH_EDITOR
EDataValidationResult UEvacWaveSet::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Waves.IsEmpty())
	{
		Context.AddError(LOCTEXT("NoWaves", "The wave set has no waves."));
		Result = EDataValidationResult::Invalid;
	}
	for (int32 Index = 0; Index < Waves.Num(); ++Index)
	{
		const FEvacWave& Wave = Waves[Index];
		const FText Number = FText::AsNumber(Index + 1);
		if (Wave.Direction.IsNone())
		{
			Context.AddError(FText::Format(LOCTEXT("NoDirection", "Wave {0} has no direction: no spawn point would send it."), Number));
			Result = EDataValidationResult::Invalid;
		}
		if (FEvacWaveRules::CountEnemies(Wave) == 0)
		{
			Context.AddError(FText::Format(LOCTEXT("EmptyWave", "Wave {0} has no enemies."), Number));
			Result = EDataValidationResult::Invalid;
		}
		for (const FEvacWaveGroup& Group : Wave.Groups)
		{
			if (!IsValid(Group.Enemy))
			{
				Context.AddError(FText::Format(LOCTEXT("NoEnemyType", "Wave {0} has a group with no enemy type."), Number));
				Result = EDataValidationResult::Invalid;
			}
		}
		if (Wave.StartTime >= HoldDuration)
		{
			Context.AddWarning(FText::Format(
				LOCTEXT("AfterHold", "Wave {0} starts at {1} s, after the hold ends at {2} s: it never comes."),
				Number, FText::AsNumber(Wave.StartTime), FText::AsNumber(HoldDuration)));
		}
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
