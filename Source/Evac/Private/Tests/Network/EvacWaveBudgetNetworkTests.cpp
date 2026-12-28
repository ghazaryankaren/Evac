#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "EngineUtils.h"
#include "Evac.h"
#include "HAL/PlatformTime.h"
#include "Settings/EvacMapSettings.h"
#include "Waves/EvacWaveSpawnPoint.h"

namespace EvacWaveBudgetNetworkTests
{
	/** Longest time one spawn point may spend on finding places for a wave, ms. */
	constexpr double BudgetMilliseconds = 5.0;

	/** The best of this many runs counts: the first one also fills the caches. */
	constexpr int32 Tries = 3;

	/** As many enemies as the largest wave in the game sends to one point. */
	constexpr int32 EnemiesAtPoint = 3;

	constexpr double MillisecondsPerSecond = 1000.0;
}

/**
 * What a wave may cost on the game's map. The survivors stand in the shelter, hundreds of meters from the spawn points and behind
 * closed doors: no enemy has a path to them, and finding that out is the longest search there is.
 */
TEST_CLASS_WITH_BASE_AND_FLAGS(WaveBudget, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	virtual const TCHAR* GetMapPackage() const override
	{
		static const FString GameMap = UEvacMapSettings::GetGameMap();
		return *GameMap;
	}

	TEST_METHOD(PlacesAreFoundWithinBudget)
	{
		FindSurvivors();
		Network.ThenServer(TEXT("Every spawn point finds its places in time"), [this](FState& State)
		{
			CheckSpawnPoints(State);
		});
	}

	void CheckSpawnPoints(const FState& State)
	{
		ASSERT_THAT(IsTrue(ServerHost.IsValid(), TEXT("No survivor of the host")));
		const FVector Goal = ServerHost->GetActorLocation();
		int32 Points = 0;
		for (TActorIterator<AEvacWaveSpawnPoint> It(State.World); It; ++It)
		{
			++Points;
			double Best = TNumericLimits<double>::Max();
			for (int32 Try = 0; Try < EvacWaveBudgetNetworkTests::Tries; ++Try)
			{
				const double StartTime = FPlatformTime::Seconds();
				const TArray<FTransform> Places = It->FindSpawnTransforms(EvacWaveBudgetNetworkTests::EnemiesAtPoint, Goal);
				Best = FMath::Min(Best, (FPlatformTime::Seconds() - StartTime) * EvacWaveBudgetNetworkTests::MillisecondsPerSecond);
				ASSERT_THAT(AreEqual(EvacWaveBudgetNetworkTests::EnemiesAtPoint, Places.Num(), TEXT("Not a place for every enemy")));
			}
			UE_LOG(LogEvac, Log, TEXT("EVAC_WAVE_BUDGET %s: %.2f ms"), *It->GetName(), Best);
			ASSERT_THAT(IsTrue(Best <= EvacWaveBudgetNetworkTests::BudgetMilliseconds,
				FString::Printf(TEXT("%s takes %.1f ms to find its places"), *It->GetName(), Best)));
		}
		ASSERT_THAT(IsTrue(Points > 0, TEXT("No spawn points on the map")));
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
