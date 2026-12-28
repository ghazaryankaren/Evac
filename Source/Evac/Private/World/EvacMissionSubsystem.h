#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EvacMissionSubsystem.generated.h"

class AActor;
class AEvacExplosiveBarrel;
class AEvacHelicopter;
class AEvacVehicle;
class AEvacWaveSpawnPoint;
class UObject;

/** Registry of the scenario's actors that the level designer places once and other code looks up, on this machine. */
UCLASS()
class UEvacMissionSubsystem final : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Null without a world. */
	static UEvacMissionSubsystem* Get(const UObject* WorldContext);

	/** The actors register themselves in BeginPlay. */
	void Register(AEvacHelicopter* InHelicopter);
	void Register(AEvacVehicle* Vehicle);
	void Register(AEvacExplosiveBarrel* Barrel);
	void Register(AEvacWaveSpawnPoint* SpawnPoint);

	/** Removes the actor, whichever type it is. */
	void Unregister(const AActor* Thing);

	/** Null on a map without a helicopter. */
	AEvacHelicopter* GetHelicopter() const
	{
		return Helicopter.Get();
	}

	TArray<AEvacVehicle*> GetVehicles() const;
	TArray<AEvacExplosiveBarrel*> GetBarrels() const;
	TArray<AEvacWaveSpawnPoint*> GetWaveSpawnPoints() const;

	/** Broadcast on the server when someone starts the engine of one of the vehicles. */
	FSimpleMulticastDelegate OnEngineStarted;

	/** Broadcast on the server when everyone has fallen, right before the survivors return to the checkpoint. */
	FSimpleMulticastDelegate OnSurvivorsReturn;

private:
	TWeakObjectPtr<AEvacHelicopter> Helicopter;
	TArray<TWeakObjectPtr<AEvacVehicle>> Vehicles;
	TArray<TWeakObjectPtr<AEvacExplosiveBarrel>> Barrels;
	TArray<TWeakObjectPtr<AEvacWaveSpawnPoint>> WaveSpawnPoints;
};
