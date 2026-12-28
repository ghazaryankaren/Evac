#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "AI/EvacEnemyDefinition.h"
#include "Characters/EvacEnemyCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "EngineUtils.h"
#include "EvacGameState.h"
#include "Interaction/EvacInteractableComponent.h"
#include "NavigationSystem.h"
#include "UObject/StrongObjectPtr.h"
#include "Waves/EvacHoldPoint.h"
#include "Waves/EvacWaveSet.h"
#include "Waves/EvacWaveSpawnPoint.h"

namespace EvacHoldNetworkTests
{
	/**
	 * A floor with a navmesh, the hold point with both player starts on its pad, and a spawn point 20 m away for each direction of the wave
	 * set. No helicopter: the match ends once every survivor stands on the pad. Neither asset is ever cooked.
	 */
	const TCHAR* const MapPackage = TEXT("/Game/Evac/Tests/L_WaveTest");
	const TCHAR* const WaveSetPath = TEXT("/Game/Evac/Tests/DA_Waves_Test.DA_Waves_Test");

	/**
	 * Tolerance for the waves and the end of the hold, game time, s: the server's timers trigger them, and the test checks once
	 * per frame.
	 */
	constexpr double TimeTolerance = 0.5;

	/** How long the guest lies on the pad after the hold, game time, s. The game checks who is there four times per second. */
	constexpr double DownOnPadSeconds = 1.5;

	/** A corner of the floor well outside the pad, and a place on the pad. */
	const FVector2D OffPad(-2500.0, -2500.0);
	const FVector2D OnPad(-200.0, -150.0);

	/** Distance between the survivors in the corner, cm. */
	constexpr double BetweenSurvivors = 200.0;

	/** How long the pad stays empty, game time, s. */
	constexpr double EmptyPadSeconds = 3.0;

	/** Tolerance between the match clocks of the two machines after the end, s. */
	constexpr float ClockTolerance = 0.01f;

	/** Real time added to the game time that a step takes according to the wave set, s: latency to the guest and slow frames. */
	constexpr double SlackSeconds = 15.0;
}

/**
 * A hold from the radio call to the end of the match, on a map made for it: the waves come on time from their directions, the
 * guest is warned of each, the hold ends when the wave set says, and the match ends once every survivor stands on the pad, but
 * not while one lies there. On an empty pad the clock stands, and once both have fallen the hold starts from the beginning. The
 * times are the test's own, far shorter than in a real hold.
 *
 * The host kills every enemy as soon as it has been counted, so nothing here depends on how a fight would go.
 */
TEST_CLASS_WITH_BASE_AND_FLAGS(Hold, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	/** Strong, to survive the garbage collection when a map loads. */
	TStrongObjectPtr<UEvacWaveSet> WaveSet;

	TWeakObjectPtr<AEvacHoldPoint> HoldPoint;
	TWeakObjectPtr<AEvacGameState> ServerGameState;

	/** The server's world times, s. */
	double HoldStartTime = 0.0;
	double WarnedTime = 0.0;
	double WaveTime = 0.0;
	double HoldEndTime = 0.0;

	/** Whether the first enemy of the awaited wave has appeared, at WaveTime. */
	bool bWaveSeen = false;

	/** When the pad was found empty, server's world time, and the time left on the clock of the hold then, s. */
	double PauseTime = 0.0;
	float PausedSecondsLeft = 0.f;

	int32 EnemiesKilled = 0;
	int32 EnemiesInWaveSet = 0;
	bool bEndedWithSurvivorDown = false;

	/** The phases that the guest's machine has announced, in order. Shared with its game state, which may outlive the test. */
	TSharedRef<TArray<EEvacMatchPhase>> GuestPhases = MakeShared<TArray<EEvacMatchPhase>>();

	virtual const TCHAR* GetMapPackage() const override
	{
		return EvacHoldNetworkTests::MapPackage;
	}

	BEFORE_EACH()
	{
		TEvacNetworkTest::Setup();
		WaveSet.Reset(LoadObject<UEvacWaveSet>(nullptr, EvacHoldNetworkTests::WaveSetPath));
		ASSERT_THAT(IsNotNull(WaveSet.Get(), TEXT("No wave set asset")));
		for (const FEvacWave& Wave : WaveSet->Waves)
		{
			EnemiesInWaveSet += FEvacWaveRules::CountEnemies(Wave);
		}
	}

	TEST_METHOD(WavesComeOnTimeFromTheirDirections)
	{
		CallHelicopter();
		for (int32 Index = 0; Index < WaveSet->Waves.Num(); ++Index)
		{
			AwaitWave(Index);
		}
		Network
			.UntilServer(TEXT("The hold ends"), [this](FState& State)
			{
				return HasHoldEnded(State);
			}, WaveSet->HoldDuration + EvacHoldNetworkTests::SlackSeconds)
			.ThenServer(TEXT("When the wave set says"), [this](FState& State)
			{
				CheckOnTime(HoldEndTime, WaveSet->HoldDuration, TEXT("The hold ended"));
			})
			.UntilGuest(TEXT("The guest knows the hold is over"), [this](FState& State)
			{
				const AEvacGameState* GameState = State.World->GetGameState<AEvacGameState>();
				return IsValid(GameState) && GameState->IsHoldFinished();
			});
	}

	TEST_METHOD(MatchEndsOnceEveryoneStandsOnPad)
	{
		CallHelicopter();
		Network
			.ThenServer(TEXT("The guest falls on the pad"), [this](FState& State)
			{
				KnockGuestDown();
			})
			.UntilServer(TEXT("The hold ends, every enemy that comes is put down"), [this](FState& State)
			{
				KillEnemies(State);
				return HasHoldEnded(State);
			}, WaveSet->HoldDuration + EvacHoldNetworkTests::SlackSeconds)
			.UntilServer(TEXT("The guest lies on the pad a while"), [this](FState& State)
			{
				return HasLainOnPad(State);
			}, EvacHoldNetworkTests::DownOnPadSeconds + EvacHoldNetworkTests::SlackSeconds)
			.ThenServer(TEXT("The match goes on; the guest gets up"), [this](FState& State)
			{
				LiftGuest();
			})
			.UntilServer(TEXT("The match ends"), [this](FState& State)
			{
				return ServerGameState.IsValid() && ServerGameState->IsMatchOver();
			})
			.UntilGuest(TEXT("The guest has the end and the results"), [this](FState& State)
			{
				return HasGuestResults(State);
			})
			.ThenGuest(TEXT("Its machine has announced every phase; without a helicopter nobody departs"), [this](FState& State)
			{
				CheckGuestPhases(State);
			});
	}

	/** The waves have to stand together with the clock: the next one comes as much later as the pad was empty. */
	TEST_METHOD(ClockStandsWhilePadIsEmpty)
	{
		CallHelicopter();
		AwaitWave(0);
		Network
			.ThenServer(TEXT("Both leave the pad"), [this](FState& State)
			{
				PlaceAt(ServerHost.Get(), EvacHoldNetworkTests::OffPad);
				PlaceAt(ServerGuest.Get(), EvacHoldNetworkTests::OffPad + FVector2D(0.0, EvacHoldNetworkTests::BetweenSurvivors));
			})
			.UntilServer(TEXT("The clock stops"), [this](FState& State)
			{
				return HasClockStopped(State);
			})
			.UntilGuest(TEXT("The guest has it stopped at the same time"), [this](FState& State)
			{
				return HasGuestClockStopped(State);
			})
			.UntilServer(TEXT("The pad stays empty a while"), [this](FState& State)
			{
				return State.World->GetTimeSeconds() > PauseTime + EvacHoldNetworkTests::EmptyPadSeconds;
			})
			.ThenServer(TEXT("The time left has not changed, nobody has come; the host returns alone"), [this](FState& State)
			{
				CheckNothingMoved(State);
				PlaceAt(ServerHost.Get(), EvacHoldNetworkTests::OnPad);
			})
			.UntilServer(TEXT("The clock goes on"), [this](FState& State)
			{
				return HasClockGoneOn(State);
			})
			.UntilGuest(TEXT("On the guest's machine too"), [](FState& State)
			{
				const AEvacGameState* GameState = State.World->GetGameState<AEvacGameState>();
				return IsValid(GameState) && GameState->IsHoldRunning() && !GameState->IsHoldPaused();
			});
		AwaitWave(1);
	}

	/** Both fall with the first wave alive. They return to a pad without enemies, and the radio works again on both machines. */
	TEST_METHOD(HoldIsLostOnceEveryoneFalls)
	{
		CallHelicopter();
		Network
			.UntilServer(TEXT("The first wave comes"), [this](FState& State)
			{
				return HasWaveCome(State, 0);
			}, WaveSet->Waves[0].StartTime + EvacHoldNetworkTests::SlackSeconds)
			.ThenServer(TEXT("Both take a deadly hit"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(HitDeadly(ServerGuest.Get()) && HitDeadly(ServerHost.Get()), TEXT("A hit was refused")));
			})
			.UntilServer(TEXT("Both stand again"), [this](FState& State)
			{
				return ServerGuest.IsValid() && ServerHost.IsValid() && !ServerGuest->IsDead() && !ServerHost->IsDead();
			})
			.ThenServer(TEXT("The pad is as before the call"), [this](FState& State)
			{
				CheckHoldLost(State);
			})
			.UntilGuest(TEXT("The guest's machine knows, and its radio can be used"), [this](FState& State)
			{
				return HasGuestLostHold(State);
			})
			.ThenServer(TEXT("Another call"), [this](FState& State)
			{
				bWaveSeen = false;
				StartHold(State);
			})
			.UntilGuest(TEXT("The guest has the helicopter's timer again"), [this](FState& State)
			{
				return HasGuestTimer(State);
			});
		AwaitWave(0);
	}

	/** The server makes the radio call, and the guest's machine gets the helicopter's timer. */
	void CallHelicopter()
	{
		FindSurvivors();
		Network
			.UntilServer(TEXT("The hold point on the server"), [this](FState& State)
			{
				return FindOnServer(State);
			})
			// The server builds the navmesh once the map has loaded. Without it the enemies would appear right on their points.
			.UntilServer(TEXT("The navigation mesh reaches every spawn point"), [](FState& State)
			{
				return AreSpawnPointsOnNavigation(State);
			})
			.UntilGuest(TEXT("The guest listens to the phases"), [this](FState& State)
			{
				return ListenToPhases(State);
			})
			.ThenServer(TEXT("The radio call"), [this](FState& State)
			{
				StartHold(State);
			})
			.UntilGuest(TEXT("The guest has the helicopter's timer"), [this](FState& State)
			{
				return HasGuestTimer(State);
			});
	}

	bool HasGuestTimer(const FState& State) const
	{
		const AEvacGameState* GameState = State.World->GetGameState<AEvacGameState>();
		return IsValid(GameState) && GameState->IsHoldRunning() && GameState->GetHoldSecondsLeft() <= WaveSet->HoldDuration;
	}

	/** The guest is warned of the wave, it comes, and the host kills it before it reaches anyone. */
	void AwaitWave(const int32 Index)
	{
		const FEvacWave& Wave = WaveSet->Waves[Index];
		Network
			.UntilGuest(TEXT("The guest is warned of the wave's direction"), [this, Index](FState& State)
			{
				return IsGuestWarnedOf(State, Index);
			}, Wave.StartTime + EvacHoldNetworkTests::SlackSeconds)
			.UntilServer(TEXT("The wave comes"), [this, Index](FState& State)
			{
				return HasWaveCome(State, Index);
			}, Wave.StartTime + EvacHoldNetworkTests::SlackSeconds)
			.ThenServer(TEXT("On time, from its direction, as many of each type as the wave set says"),
				[this, Index](FState& State)
			{
				CheckWave(State, Index);
				KillEnemies(State);
			});
	}

	bool FindOnServer(const FState& State)
	{
		ServerGameState = State.World->GetGameState<AEvacGameState>();
		const TActorIterator<AEvacHoldPoint> FoundPoint(State.World);
		HoldPoint = FoundPoint ? *FoundPoint : nullptr;
		return ServerGameState.IsValid() && HoldPoint.IsValid();
	}

	bool ListenToPhases(const FState& State) const
	{
		AEvacGameState* GameState = State.World->GetGameState<AEvacGameState>();
		if (!IsValid(GameState))
		{
			return false;
		}
		GameState->OnMatchPhaseChanged.AddLambda([Phases = GuestPhases](const EEvacMatchPhase NewPhase)
		{
			Phases->Add(NewPhase);
		});
		return true;
	}

	void CheckGuestPhases(const FState& State)
	{
		const TArray<EEvacMatchPhase> Wanted = { EEvacMatchPhase::Hold, EEvacMatchPhase::Boarding, EEvacMatchPhase::Over };
		ASSERT_THAT(IsTrue(*GuestPhases == Wanted, TEXT("The guest's machine did not announce the hold, the boarding and the end")));
		const AEvacGameState* GameState = State.World->GetGameState<AEvacGameState>();
		ASSERT_THAT(IsTrue(IsValid(GameState) && !GameState->IsDeparting(), TEXT("The match departs without a helicopter")));
	}

	void StartHold(const FState& State)
	{
		ASSERT_THAT(IsTrue(HoldPoint.IsValid() && ServerGameState.IsValid(), TEXT("The hold point or the game state is gone")));
		ASSERT_THAT(IsTrue(HoldPoint->GetWaveSet() == WaveSet.Get(), TEXT("The map's hold point plays another wave set")));
		ASSERT_THAT(IsTrue(WaveSet->Waves.Num() > 0, TEXT("The wave set has no waves")));
		HoldPoint->StartHold();
		HoldStartTime = State.World->GetTimeSeconds();
		ASSERT_THAT(IsTrue(ServerGameState->IsHoldRunning(), TEXT("The radio call started no hold")));
	}

	/** Polled. Also records the time, by the server's clock. */
	bool IsGuestWarnedOf(const FState& State, const int32 Index)
	{
		WarnedTime = ServerWorld.IsValid() ? ServerWorld->GetTimeSeconds() : 0.0;
		const AEvacGameState* GameState = State.World->GetGameState<AEvacGameState>();
		FText Warned;
		if (!IsValid(GameState) || !GameState->TryGetIncomingWave(Warned))
		{
			return false;
		}
		// Both machines have the same map, so the guest's own spawn points name the direction as the HUD does.
		for (TActorIterator<AEvacWaveSpawnPoint> It(State.World); It; ++It)
		{
			if (It->GetDirection() == WaveSet->Waves[Index].Direction)
			{
				return Warned.EqualTo(It->GetDirectionText());
			}
		}
		return false;
	}

	static bool AreSpawnPointsOnNavigation(const FState& State)
	{
		const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(State.World);
		if (!IsValid(Navigation))
		{
			return false;
		}
		int32 Points = 0;
		for (TActorIterator<AEvacWaveSpawnPoint> It(State.World); It; ++It)
		{
			++Points;
			FNavLocation OnMesh;
			if (!Navigation->ProjectPointToNavigation(It->GetActorLocation(), OnMesh))
			{
				return false;
			}
		}
		return Points > 0;
	}

	/** Polled. Also records when the clock stopped and at what time left. */
	bool HasClockStopped(const FState& State)
	{
		if (!ServerGameState.IsValid() || !ServerGameState->IsHoldPaused())
		{
			return false;
		}
		PauseTime = State.World->GetTimeSeconds();
		PausedSecondsLeft = ServerGameState->GetHoldSecondsLeft();
		return true;
	}

	bool HasGuestClockStopped(const FState& State) const
	{
		const AEvacGameState* GameState = State.World->GetGameState<AEvacGameState>();
		return IsValid(GameState) && GameState->IsHoldPaused()
			&& FMath::IsNearlyEqual(GameState->GetHoldSecondsLeft(), PausedSecondsLeft, EvacHoldNetworkTests::ClockTolerance);
	}

	void CheckNothingMoved(const FState& State)
	{
		ASSERT_THAT(IsTrue(ServerGameState.IsValid() && ServerGameState->IsHoldPaused(), TEXT("The clock runs on an empty pad")));
		ASSERT_THAT(IsNear(PausedSecondsLeft, ServerGameState->GetHoldSecondsLeft(), EvacHoldNetworkTests::ClockTolerance));
		ASSERT_THAT(AreEqual(0, CountLivingEnemies(State), TEXT("Enemies have come while the clock stood")));
	}

	/** Polled. Also moves HoldStartTime by the length of the stop, because the waves are timed by the clock of the hold. */
	bool HasClockGoneOn(const FState& State)
	{
		if (!ServerGameState.IsValid() || ServerGameState->IsHoldPaused())
		{
			return false;
		}
		HoldStartTime = State.World->GetTimeSeconds() + ServerGameState->GetHoldSecondsLeft() - WaveSet->HoldDuration;
		return true;
	}

	void CheckHoldLost(const FState& State)
	{
		ASSERT_THAT(IsTrue(ServerGameState.IsValid() && HoldPoint.IsValid(), TEXT("The hold point or the game state is gone")));
		ASSERT_THAT(IsTrue(ServerGameState->GetPhase() == EEvacMatchPhase::InProgress, TEXT("The hold goes on after both have fallen")));
		ASSERT_THAT(IsFalse(HoldPoint->HasStarted(), TEXT("The hold point still takes the hold for started")));
		ASSERT_THAT(AreEqual(0, CountLivingEnemies(State), TEXT("Enemies of the lost hold are still there")));
	}

	bool HasGuestLostHold(const FState& State) const
	{
		const TActorIterator<AEvacHoldPoint> Pad(State.World);
		const UEvacInteractableComponent* Radio = Pad ? Pad->FindComponentByClass<UEvacInteractableComponent>() : nullptr;
		const TArray<EEvacMatchPhase> Wanted = { EEvacMatchPhase::Hold, EEvacMatchPhase::InProgress };
		return IsValid(Radio) && Radio->IsInteractionEnabled() && *GuestPhases == Wanted;
	}

	static bool IsLivingEnemy(const AEvacEnemyCharacter* Enemy)
	{
		return IsValid(Enemy) && !Enemy->IsDead();
	}

	static int32 CountLivingEnemies(const FState& State)
	{
		int32 Living = 0;
		for (TActorIterator<AEvacEnemyCharacter> It(State.World); It; ++It)
		{
			Living += IsLivingEnemy(*It) ? 1 : 0;
		}
		return Living;
	}

	/**
	 * Polled. Also records the first frame in which an enemy is on the map. The previous wave is dead by then, and the enemies of this
	 * one spawn one per frame.
	 */
	bool HasWaveCome(const FState& State, const int32 Index)
	{
		const int32 Come = CountLivingEnemies(State);
		if (Come > 0 && !bWaveSeen)
		{
			bWaveSeen = true;
			WaveTime = State.World->GetTimeSeconds();
		}
		return Come >= FEvacWaveRules::CountEnemies(WaveSet->Waves[Index]);
	}

	void CheckOnTime(const double Time, const double SecondsAfterCall, const TCHAR* What)
	{
		const double Off = Time - HoldStartTime - SecondsAfterCall;
		ASSERT_THAT(IsTrue(FMath::Abs(Off) <= EvacHoldNetworkTests::TimeTolerance,
			FString::Printf(TEXT("%s %.2f s off its time, %.0f s after the call"), What, Off, SecondsAfterCall)));
	}

	void CheckWave(const FState& State, const int32 Index)
	{
		const FEvacWave& Wave = WaveSet->Waves[Index];
		CheckOnTime(WaveTime, Wave.StartTime, TEXT("The wave came"));
		// If a wave comes sooner after the call than its warning time, it is announced at the call.
		const double Ahead = FMath::Min(Wave.WarningTime, Wave.StartTime);
		ASSERT_THAT(IsTrue(WaveTime - WarnedTime >= Ahead - EvacHoldNetworkTests::TimeTolerance,
			FString::Printf(TEXT("The guest was warned %.2f s ahead of the wave, the wave set says %.2f"), WaveTime - WarnedTime, Ahead)));
		TMap<const UEvacEnemyDefinition*, int32> Wanted;
		for (const FEvacWaveGroup& Group : Wave.Groups)
		{
			Wanted.FindOrAdd(Group.Enemy.Get()) += Group.Count;
		}
		TMap<const UEvacEnemyDefinition*, int32> Came;
		for (TActorIterator<AEvacEnemyCharacter> It(State.World); It; ++It)
		{
			if (IsLivingEnemy(*It))
			{
				++Came.FindOrAdd(It->GetEnemyDefinition());
				ASSERT_THAT(IsTrue(FindNearestDirection(State, It->GetActorLocation()) == Wave.Direction,
					FString::Printf(TEXT("An enemy at %s, not by a spawn point of %s"), *It->GetActorLocation().ToCompactString(),
						*Wave.Direction.ToString())));
			}
		}
		ASSERT_THAT(IsTrue(Came.OrderIndependentCompareEqual(Wanted),
			FString::Printf(TEXT("The enemies of wave %d are not those the wave set names"), Index + 1)));
	}

	/**
	 * Returns the direction of the spawn point nearest to a location. On the test map an enemy appears closer to its own point
	 * than half the distance to the next one, so this is the direction it came from.
	 */
	static FName FindNearestDirection(const FState& State, const FVector& Location)
	{
		FName Direction;
		double Nearest = TNumericLimits<double>::Max();
		for (TActorIterator<AEvacWaveSpawnPoint> It(State.World); It; ++It)
		{
			const double Distance = FVector::DistSquared2D(It->GetActorLocation(), Location);
			if (Distance < Nearest)
			{
				Nearest = Distance;
				Direction = It->GetDirection();
			}
		}
		return Direction;
	}

	/** Kills with the host's hits, so that the kills count for the host in the results. */
	void KillEnemies(const FState& State)
	{
		for (TActorIterator<AEvacEnemyCharacter> It(State.World); It; ++It)
		{
			if (IsLivingEnemy(*It))
			{
				HitDeadly(*It, ServerHost.Get());
				EnemiesKilled += It->IsDead() ? 1 : 0;
			}
		}
		bWaveSeen = false;
	}

	/** Polled. Also records the time. */
	bool HasHoldEnded(const FState& State)
	{
		HoldEndTime = State.World->GetTimeSeconds();
		return ServerGameState.IsValid() && ServerGameState->IsHoldFinished();
	}

	void KnockGuestDown()
	{
		ASSERT_THAT(IsTrue(HitDeadly(ServerGuest.Get()) && ServerGuest->IsDead(), TEXT("The guest did not fall")));
	}

	/** Polled. Also checks that the match does not end in the meantime. */
	bool HasLainOnPad(const FState& State)
	{
		if (!ServerGameState.IsValid() || !ServerGuest.IsValid())
		{
			return true;
		}
		bEndedWithSurvivorDown |= ServerGameState->IsMatchOver();
		return State.World->GetTimeSeconds() > HoldEndTime + EvacHoldNetworkTests::DownOnPadSeconds;
	}

	void LiftGuest()
	{
		ASSERT_THAT(IsTrue(ServerGameState.IsValid() && ServerGuest.IsValid() && ServerHost.IsValid(), TEXT("Somebody is gone")));
		ASSERT_THAT(IsFalse(bEndedWithSurvivorDown, TEXT("The match ended with a survivor down on the pad")));
		ASSERT_THAT(AreEqual(EnemiesInWaveSet, EnemiesKilled, TEXT("Not every enemy of the wave set came during the hold")));
		// Otherwise the match would be waiting for a different reason than the one under test.
		const bool bBothOnPad = ServerGameState->IsInLandingZone(ServerGuest->GetActorLocation())
			&& ServerGameState->IsInLandingZone(ServerHost->GetActorLocation());
		ASSERT_THAT(IsTrue(bBothOnPad && !ServerHost->IsDead(), TEXT("Not both on the pad, the host standing")));
		ServerGuest->Revive();
	}

	/** Checks the end of the match, its length and what each survivor did, as the results screen shows them. */
	bool HasGuestResults(const FState& State) const
	{
		const AEvacGameState* GameState = State.World->GetGameState<AEvacGameState>();
		const AEvacSurvivorCharacter* Own = FindOwnSurvivor(State);
		const AEvacSurvivorCharacter* HostCopy = FindCopy(State.World, ServerHost);
		if (!IsValid(GameState) || !IsValid(Own) || !IsValid(HostCopy) || !ServerGameState.IsValid() || !GameState->IsMatchOver())
		{
			return false;
		}
		const bool bSameLength = FMath::IsNearlyEqual(GameState->GetMatchSeconds(), ServerGameState->GetMatchSeconds(),
			EvacHoldNetworkTests::ClockTolerance);
		const bool bStats = Own->GetStats().Falls == 1 && EnemiesKilled > 0 && HostCopy->GetStats().Kills == EnemiesKilled;
		return bSameLength && bStats;
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
