#include "World/EvacWalkZoneSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "World/EvacWalkZone.h"

UEvacWalkZoneSubsystem* UEvacWalkZoneSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
	return UWorld::GetSubsystem<UEvacWalkZoneSubsystem>(World);
}

bool UEvacWalkZoneSubsystem::IsInZone(const FVector& Point) const
{
	for (const TWeakObjectPtr<AEvacWalkZone>& Zone : Zones)
	{
		if (Zone.IsValid() && Zone->Contains(Point))
		{
			return true;
		}
	}
	return false;
}

void UEvacWalkZoneSubsystem::AddZone(AEvacWalkZone* Zone)
{
	Zones.AddUnique(Zone);
}

void UEvacWalkZoneSubsystem::RemoveZone(AEvacWalkZone* Zone)
{
	Zones.Remove(Zone);
}
