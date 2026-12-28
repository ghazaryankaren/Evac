#include "World/EvacMissionSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Vehicle/EvacVehicle.h"
#include "Waves/EvacHelicopter.h"
#include "Waves/EvacWaveSpawnPoint.h"
#include "World/EvacExplosiveBarrel.h"

namespace EvacMissionSubsystem
{
	template <typename ThingType>
	void Add(TArray<TWeakObjectPtr<ThingType>>& Things, ThingType* Thing)
	{
		if (IsValid(Thing))
		{
			Things.AddUnique(Thing);
		}
	}

	template <typename ThingType>
	TArray<ThingType*> GetValid(const TArray<TWeakObjectPtr<ThingType>>& Things)
	{
		TArray<ThingType*> Found;
		for (const TWeakObjectPtr<ThingType>& Entry : Things)
		{
			if (ThingType* Thing = Entry.Get(); IsValid(Thing))
			{
				Found.Add(Thing);
			}
		}
		return Found;
	}
}

UEvacMissionSubsystem* UEvacMissionSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
	return UWorld::GetSubsystem<UEvacMissionSubsystem>(World);
}

void UEvacMissionSubsystem::Register(AEvacHelicopter* InHelicopter)
{
	Helicopter = InHelicopter;
}

void UEvacMissionSubsystem::Register(AEvacVehicle* Vehicle)
{
	EvacMissionSubsystem::Add(Vehicles, Vehicle);
}

void UEvacMissionSubsystem::Register(AEvacExplosiveBarrel* Barrel)
{
	EvacMissionSubsystem::Add(Barrels, Barrel);
}

void UEvacMissionSubsystem::Register(AEvacWaveSpawnPoint* SpawnPoint)
{
	EvacMissionSubsystem::Add(WaveSpawnPoints, SpawnPoint);
}

void UEvacMissionSubsystem::Unregister(const AActor* Thing)
{
	const auto IsThing = [Thing](const TWeakObjectPtr<AActor>& Entry)
	{
		return Entry == Thing;
	};
	if (Helicopter == Thing)
	{
		Helicopter = nullptr;
	}
	Vehicles.RemoveAll(IsThing);
	Barrels.RemoveAll(IsThing);
	WaveSpawnPoints.RemoveAll(IsThing);
}

TArray<AEvacVehicle*> UEvacMissionSubsystem::GetVehicles() const
{
	return EvacMissionSubsystem::GetValid(Vehicles);
}

TArray<AEvacExplosiveBarrel*> UEvacMissionSubsystem::GetBarrels() const
{
	return EvacMissionSubsystem::GetValid(Barrels);
}

TArray<AEvacWaveSpawnPoint*> UEvacMissionSubsystem::GetWaveSpawnPoints() const
{
	return EvacMissionSubsystem::GetValid(WaveSpawnPoints);
}
