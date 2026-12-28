#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EvacWalkZoneSubsystem.generated.h"

class AEvacWalkZone;
class UObject;

/** Registry of the walk zones in the world, so that the movement component can check them without searching the level. */
UCLASS()
class UEvacWalkZoneSubsystem final : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UEvacWalkZoneSubsystem* Get(const UObject* WorldContext);

	bool IsInZone(const FVector& Point) const;

	/** Called by a zone at the start of play. */
	void AddZone(AEvacWalkZone* Zone);

	/** Called by a zone at the end of play. */
	void RemoveZone(AEvacWalkZone* Zone);

private:
	TArray<TWeakObjectPtr<AEvacWalkZone>> Zones;
};
