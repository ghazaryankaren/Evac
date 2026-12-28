#include "Camera/EvacEnvQueryGenerator_LeanOut.h"

#include "Camera/EvacPeekTrace.h"
#include "Characters/EvacCharacter.h"
#include "Engine/World.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_Point.h"

UEvacEnvQueryGenerator_LeanOut::UEvacEnvQueryGenerator_LeanOut(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ItemType = UEnvQueryItemType_Point::StaticClass();
}

void UEvacEnvQueryGenerator_LeanOut::GenerateItems(FEnvQueryInstance& QueryInstance) const
{
	const AEvacCharacter* Who = Cast<AEvacCharacter>(QueryInstance.Owner.Get());
	if (!IsValid(Who) || !IsValid(QueryInstance.World))
	{
		return;
	}
	const FVector Ahead = Who->GetBaseAimRotation().Vector();
	const FVector Straight = Who->GetPeekPoint(0);
	if (!UE::Evac::Peek::IsBlocked(QueryInstance.World, Who, Straight, Straight + Ahead * CoverDistance))
	{
		return;
	}
	// The path from the center of the body to the point has to be clear too, because that is where the survivor leans from.
	const FVector Middle(Who->GetActorLocation().X, Who->GetActorLocation().Y, Straight.Z);
	for (const int32 Side : { -1, 1 })
	{
		const FVector Point = Who->GetPeekPoint(Side);
		if (!UE::Evac::Peek::IsBlocked(QueryInstance.World, Who, Middle, Point))
		{
			QueryInstance.AddItemData<UEnvQueryItemType_Point>(FNavLocation(Point));
		}
	}
}

FText UEvacEnvQueryGenerator_LeanOut::GetDescriptionTitle() const
{
	return INVTEXT("Lean out points: left and right of the querier");
}

FText UEvacEnvQueryGenerator_LeanOut::GetDescriptionDetails() const
{
	return FText::Format(INVTEXT("behind a cover nearer than {0} cm"), FText::AsNumber(FMath::RoundToInt(CoverDistance)));
}
