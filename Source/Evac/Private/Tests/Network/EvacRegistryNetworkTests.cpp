#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "Vehicle/EvacVehicle.h"
#include "Waves/EvacHelicopter.h"
#include "Waves/EvacWaveSpawnPoint.h"
#include "World/EvacCharacterSubsystem.h"
#include "World/EvacExplosiveBarrel.h"
#include "World/EvacMissionSubsystem.h"

namespace EvacRegistryNetworkTests
{
	const TCHAR* const WaveMapPackage = TEXT("/Game/Evac/Tests/L_WaveTest");

	/** Whether the registry returns exactly what is in the world, in any order. */
	template <typename ActorType>
	bool IsSameAsInWorld(const TArray<ActorType*>& Registered, const UWorld* World)
	{
		int32 InWorld = 0;
		for (TActorIterator<ActorType> It(World); It; ++It)
		{
			++InWorld;
			if (!Registered.Contains(*It))
			{
				return false;
			}
		}
		return Registered.Num() == InWorld;
	}

	bool IsMissionAsInWorld(const UWorld* World)
	{
		const UEvacMissionSubsystem* Mission = UEvacMissionSubsystem::Get(World);
		if (!IsValid(Mission))
		{
			return false;
		}
		const TActorIterator<AEvacHelicopter> Helicopter(World);
		return Mission->GetHelicopter() == (Helicopter ? *Helicopter : nullptr)
			&& IsSameAsInWorld(Mission->GetVehicles(), World)
			&& IsSameAsInWorld(Mission->GetBarrels(), World)
			&& IsSameAsInWorld(Mission->GetWaveSpawnPoints(), World);
	}

	int32 CountSurvivors(const UWorld* World)
	{
		const UEvacCharacterSubsystem* Characters = UEvacCharacterSubsystem::Get(World);
		return IsValid(Characters) ? Characters->GetSurvivors().Num() : INDEX_NONE;
	}
}

/** Each machine has its own registries, and they hold what is on its map. */
TEST_CLASS_WITH_BASE_AND_FLAGS(Registries, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	TEST_METHOD(BothMachinesKnowSurvivorsAndMission)
	{
		FindSurvivors();
		Network
			.UntilServer(TEXT("The server has both survivors and everything placed"), [this](FState& State)
			{
				return HasBothSurvivors(State);
			})
			.UntilGuest(TEXT("The guest has both survivors and everything placed"), [this](FState& State)
			{
				return HasBothSurvivors(State);
			})
			.ThenServer(TEXT("The host's survivor leaves the game"), [this](FState& State)
			{
				ServerHost->Destroy();
				ASSERT_THAT(AreEqual(1, EvacRegistryNetworkTests::CountSurvivors(State.World)));
			})
			.UntilGuest(TEXT("The guest's machine forgets it too"), [this](FState& State)
			{
				return EvacRegistryNetworkTests::CountSurvivors(State.World) == 1;
			});
	}

	bool HasBothSurvivors(const FState& State) const
	{
		return EvacRegistryNetworkTests::CountSurvivors(State.World) == 2 && EvacRegistryNetworkTests::IsMissionAsInWorld(State.World);
	}
};

/** The same on the wave map, which has the wave spawn points. */
TEST_CLASS_WITH_BASE_AND_FLAGS(WaveRegistries, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	virtual const TCHAR* GetMapPackage() const override
	{
		return EvacRegistryNetworkTests::WaveMapPackage;
	}

	TEST_METHOD(ServerKnowsWaveSpawnPoints)
	{
		FindSurvivors();
		Network.ThenServer(TEXT("Every point is registered"), [this](FState& State)
		{
			CheckWaveSpawnPoints(State.World);
		});
	}

	void CheckWaveSpawnPoints(const UWorld* World)
	{
		const UEvacMissionSubsystem* Mission = UEvacMissionSubsystem::Get(World);
		ASSERT_THAT(IsNotNull(Mission));
		ASSERT_THAT(IsFalse(Mission->GetWaveSpawnPoints().IsEmpty()));
		ASSERT_THAT(IsTrue(EvacRegistryNetworkTests::IsMissionAsInWorld(World)));
	}
};

#endif
#endif
