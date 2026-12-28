#include "Camera/EvacEnvQueryTest_ViewAhead.h"

#include "Camera/EvacPeekTrace.h"
#include "Characters/EvacCharacter.h"
#include "Engine/World.h"
#include "EnvironmentQuery/EnvQuery.h"
#include "EnvironmentQuery/EnvQueryManager.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_Point.h"

UEvacEnvQueryTest_ViewAhead::UEvacEnvQueryTest_ViewAhead(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Cost = EEnvTestCost::High;
	ValidItemType = UEnvQueryItemType_VectorBase::StaticClass();
	TestPurpose = EEnvTestPurpose::Filter;
	FilterType = EEnvTestFilterType::Match;
	SetWorkOnFloatValues(false);
}

void UEvacEnvQueryTest_ViewAhead::RunTest(FEnvQueryInstance& QueryInstance) const
{
	const AEvacCharacter* Who = Cast<AEvacCharacter>(QueryInstance.Owner.Get());
	if (!IsValid(Who) || !IsValid(QueryInstance.World))
	{
		return;
	}
	BoolValue.BindData(QueryInstance.Owner.Get(), QueryInstance.QueryID);
	const bool bWanted = BoolValue.GetValue();
	const FVector Ahead = Who->GetBaseAimRotation().Vector() * ClearDistance;
	for (FEnvQueryInstance::ItemIterator It(this, QueryInstance); It; ++It)
	{
		const FVector From = GetItemLocation(QueryInstance, It.GetIndex());
		It.SetScore(TestPurpose, FilterType, !UE::Evac::Peek::IsBlocked(QueryInstance.World, Who, From, From + Ahead), bWanted);
	}
}

FText UEvacEnvQueryTest_ViewAhead::GetDescriptionTitle() const
{
	return INVTEXT("Clear view ahead");
}

FText UEvacEnvQueryTest_ViewAhead::GetDescriptionDetails() const
{
	return FText::Format(INVTEXT("nothing for {0} cm along the querier's aim"), FText::AsNumber(FMath::RoundToInt(ClearDistance)));
}
