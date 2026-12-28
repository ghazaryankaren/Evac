#include "Match/EvacMatchItems.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Evac.h"
#include "Vehicle/EvacGasCan.h"

namespace EvacActorTags
{
	/** Marks the gas cans of which only one is kept. */
	const FName GasCanSpot(TEXT("EvacGasCanSpot"));

	/** Marks items on the map for a second player. They are removed when the host plays alone with the bot. */
	const FName SecondPlayerOnly(TEXT("EvacSecondPlayerOnly"));
}

void FEvacMatchItems::KeepOneGasCan(UWorld* World)
{
	TArray<AEvacGasCan*> CanSpots;
	for (TActorIterator<AEvacGasCan> It(World); It; ++It)
	{
		if (It->ActorHasTag(EvacActorTags::GasCanSpot))
		{
			CanSpots.Add(*It);
		}
	}
	if (CanSpots.Num() <= 1)
	{
		return;
	}
	const int32 Kept = FMath::RandRange(0, CanSpots.Num() - 1);
	UE_LOG(LogEvac, Log, TEXT("Game: of %d gas cans %s stays"), CanSpots.Num(), *GetNameSafe(CanSpots[Kept]));
	for (int32 Index = 0; Index < CanSpots.Num(); ++Index)
	{
		if (Index != Kept)
		{
			CanSpots[Index]->Destroy();
		}
	}
}

void FEvacMatchItems::RemoveSecondPlayerThings(UWorld* World)
{
	// Collected first, because destroying an actor would disturb the iterator.
	TArray<AActor*> Things;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(EvacActorTags::SecondPlayerOnly))
		{
			Things.Add(*It);
		}
	}
	for (AActor* Thing : Things)
	{
		UE_LOG(LogEvac, Log, TEXT("Game: alone with the bot, %s removed (second player only)"), *GetNameSafe(Thing));
		Thing->Destroy();
	}
}
