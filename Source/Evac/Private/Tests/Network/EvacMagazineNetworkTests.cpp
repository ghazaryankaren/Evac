#include "Tests/Network/EvacRifleNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "EvacGameplayTags.h"
#include "GameFramework/WorldSettings.h"
#include "GameplayPrediction.h"

namespace EvacMagazineNetworkTests
{
	/** At 0.1 s each, longer than a shot and its answer take. */
	constexpr int32 BurstShots = 8;

	/** How many times faster a machine with a speed cheat runs. Each of its frames is longer than the pause between two shots. */
	constexpr float SpeedCheat = 8.f;

	/**
	 * This many shots in a row, in well under a second, are more than the server accepts: it saves up a second of fire for a bad
	 * connection, 10 shots of the rifle, and adds what the rifle fires in the meantime.
	 */
	constexpr int32 ShotsTooMany = 24;

	/** How many of the server's answers in a row are lost in the middle of a burst. */
	constexpr int32 LostAnswers = 2;
}

/**
 * The guest counts its shots and reloads ahead of the server. Under lag its counter does not jump, and the server takes back
 * whatever its machine fakes: shots and a reload faster than the rifle's.
 */
TEST_CLASS_WITH_BASE_AND_FLAGS(GuestRounds, TEXT("EvacNet"), TEvacRifleNetworkTest, NetworkTestContext)
{
	/** The guest's counter in the last frame, and every change in it other than one round down. */
	int32 LastShown = 0;
	FString Jumps;

	/**
	 * A burst under lag: the answers to the first shots arrive while the later ones are still in flight. As long as no packet is
	 * lost, the guest's counter goes down with every shot and never jumps, neither back up nor one round too far.
	 */
	TEST_METHOD(CounterFallsSteadilyInBurst)
	{
		ArmGuest();
		Network
			.ThenServer(TEXT("The server's magazine before the burst"), [this](FState& State)
			{
				NoteServerMagazine();
			})
			.ThenGuest(TEXT("The guest holds the trigger"), [this](FState& State)
			{
				StartBurst(EvacMagazineNetworkTests::BurstShots);
			})
			.UntilGuest(TEXT("The burst is fired"), [this](FState& State)
			{
				WatchCounter();
				return LastShown <= GuestMagazine - EvacMagazineNetworkTests::BurstShots;
			})
			.ThenGuest(TEXT("The guest lets go"), [this](FState& State)
			{
				PressTrigger(/*bDown=*/ false);
			})
			.UntilGuest(TEXT("The guest has the server's count"), [this](FState& State)
			{
				WatchCounter();
				return HasSettled(State, HasServerMagazine());
			})
			.ThenGuest(TEXT("The counter never jumped"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(Jumps.IsEmpty(), FString::Printf(TEXT("The counter jumped: %s"), *Jumps)));
			});
	}

	/**
	 * The server's answers to a few shots in the middle of a burst are lost, so the answer to a later shot arrives first. It covers
	 * the earlier ones too: the counter must not take their rounds twice and then give them back.
	 */
	TEST_METHOD(CounterFallsSteadilyAfterLostAnswers)
	{
		ArmGuest();
		Network
			.ThenServer(TEXT("The server's magazine before the burst"), [this](FState& State)
			{
				NoteServerMagazine();
			})
			.ThenGuest(TEXT("The guest holds the trigger"), [this](FState& State)
			{
				StartBurst(EvacMagazineNetworkTests::BurstShots);
			})
			.UntilServer(TEXT("The server counts the first shot"), [this](FState& State)
			{
				WatchCounter();
				return GetMagazineInHand(ServerGuest.Get()) < ServerMagazine;
			})
			.ThenServer(TEXT("Its next answers are lost"), [this](FState& State)
			{
				SetLoss(State, /*LossPercent=*/ 100);
			})
			.UntilServer(TEXT("The server counts more shots"), [this](FState& State)
			{
				WatchCounter();
				return GetMagazineInHand(ServerGuest.Get()) < ServerMagazine - EvacMagazineNetworkTests::LostAnswers;
			})
			.ThenServer(TEXT("Its answers pass again"), [this](FState& State)
			{
				SetLoss(State, /*LossPercent=*/ 0);
			})
			.UntilGuest(TEXT("The burst is fired"), [this](FState& State)
			{
				WatchCounter();
				return LastShown <= GuestMagazine - EvacMagazineNetworkTests::BurstShots;
			})
			.ThenGuest(TEXT("The guest lets go"), [this](FState& State)
			{
				PressTrigger(/*bDown=*/ false);
			})
			.UntilGuest(TEXT("The guest has the server's count"), [this](FState& State)
			{
				WatchCounter();
				return HasSettled(State, HasServerMagazine());
			})
			.ThenGuest(TEXT("The counter never jumped"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(Jumps.IsEmpty(), FString::Printf(TEXT("The counter jumped: %s"), *Jumps)));
			});
	}

	/**
	 * The guest's machine runs too fast, as with a speed cheat, and its rifle fires faster than the server allows. The server
	 * refuses the excess, and the guest, who has counted every shot, returns to the server's magazine.
	 */
	TEST_METHOD(RefusedShotsComeBack)
	{
		ArmGuest();
		Network
			.ThenServer(TEXT("The server's magazine before the burst"), [this](FState& State)
			{
				NoteServerMagazine();
			})
			.ThenGuest(TEXT("A guest who runs too fast holds the trigger"), [this](FState& State)
			{
				SetSpeed(State, EvacMagazineNetworkTests::SpeedCheat);
				StartBurst(EvacMagazineNetworkTests::ShotsTooMany);
			})
			.UntilGuest(TEXT("The guest has counted more shots than the server takes"), [this](FState& State)
			{
				return GetMagazineInHand(GuestSurvivor.Get()) <= GuestMagazine - EvacMagazineNetworkTests::ShotsTooMany;
			})
			.ThenGuest(TEXT("The guest lets go"), [this](FState& State)
			{
				PressTrigger(/*bDown=*/ false);
				SetSpeed(State, 1.f);
			})
			.UntilGuest(TEXT("The guest has the server's count"), [this](FState& State)
			{
				return HasSettled(State, HasServerMagazine());
			})
			.ThenServer(TEXT("The server has taken some of the shots and refused the others"), [this](FState& State)
			{
				CheckPartOfBurstTaken();
			});
	}

	/**
	 * The same machine reloads in a fraction of the time. The server does not count that reload, and since its own numbers do not
	 * change, only its correction takes the full magazine away from the guest again.
	 */
	TEST_METHOD(RefusedReloadComesBack)
	{
		ArmGuest();
		FireOnce();
		Network
			.UntilGuest(TEXT("The guest has the server's count"), [this](FState& State)
			{
				return HasSettled(State, HasServerMagazine());
			})
			.ThenGuest(TEXT("A guest who runs too fast reloads"), [this](FState& State)
			{
				SetSpeed(State, EvacMagazineNetworkTests::SpeedCheat);
				Reload();
			})
			.UntilGuest(TEXT("The guest sees a full magazine"), [this](FState& State)
			{
				return GetMagazineInHand(GuestSurvivor.Get()) == Rifle->MagazineSize;
			})
			.ThenGuest(TEXT("The guest runs as it should again"), [this](FState& State)
			{
				SetSpeed(State, 1.f);
			})
			.UntilGuest(TEXT("The guest has the server's count"), [this](FState& State)
			{
				return HasSettled(State, HasServerMagazine());
			})
			.ThenServer(TEXT("The server has not reloaded"), [this](FState& State)
			{
				ASSERT_THAT(AreEqual(ServerMagazine - 1, GetMagazineInHand(ServerGuest.Get())));
			});
	}

	/**
	 * The server reloads and counts a shot before it sends anything, as if the update in between were lost. Its magazine is back at
	 * the number that the guest knows, and the guest, who has reloaded too, must still end up with that number.
	 */
	TEST_METHOD(ShotRightAfterReloadIsCounted)
	{
		ArmGuest();
		FireOnce();
		Network
			.UntilGuest(TEXT("The guest has the server's count"), [this](FState& State)
			{
				return HasSettled(State, HasServerMagazine());
			})
			.ThenGuest(TEXT("The guest reloads"), [this](FState& State)
			{
				ReloadOnGuest();
			})
			.ThenServer(TEXT("The server reloads and counts a shot at once"), [this](FState& State)
			{
				ReloadAndShootOnServer();
			})
			.UntilGuest(TEXT("The guest has the server's count again"), [this](FState& State)
			{
				return HasSettled(State, HasServerMagazine());
			});
	}

	void ReloadOnGuest()
	{
		ASSERT_THAT(IsTrue(GuestSurvivor.IsValid(), TEXT("The guest's survivor is gone")));
		GuestSurvivor->GetEquipment()->ReloadHand();
		ASSERT_THAT(AreEqual(Rifle->MagazineSize, GetMagazineInHand(GuestSurvivor.Get())));
	}

	void ReloadAndShootOnServer()
	{
		ASSERT_THAT(IsTrue(ServerGuest.IsValid(), TEXT("The guest's survivor on the server is gone")));
		const int32 KnownToGuest = GetMagazineInHand(ServerGuest.Get());
		ServerGuest->GetEquipment()->ReloadHand();
		ASSERT_THAT(IsTrue(ServerGuest->GetEquipment()->SpendRound(FPredictionKey())));
		ASSERT_THAT(AreEqual(KnownToGuest, GetMagazineInHand(ServerGuest.Get())));
	}

	void StartBurst(const int32 Shots)
	{
		GuestMagazine = GetMagazineInHand(GuestSurvivor.Get());
		LastShown = GuestMagazine;
		ASSERT_THAT(IsTrue(GuestMagazine > Shots, TEXT("Too few rounds for the burst")));
		PressTrigger(/*bDown=*/ true);
	}

	void CheckPartOfBurstTaken()
	{
		const int32 OnServer = GetMagazineInHand(ServerGuest.Get());
		ASSERT_THAT(IsTrue(OnServer < ServerMagazine, TEXT("The server took no shot")));
		ASSERT_THAT(IsTrue(OnServer > ServerMagazine - EvacMagazineNetworkTests::ShotsTooMany, TEXT("The server refused no shot")));
	}

	void Reload()
	{
		ASSERT_THAT(IsTrue(GuestSurvivor.IsValid(), TEXT("The guest's survivor is gone")));
		const FGameplayTagContainer ReloadTag(UE::Evac::GameplayTags::Ability_Reload);
		ASSERT_THAT(IsTrue(GuestSurvivor->GetAbilitySystemComponent()->TryActivateAbilitiesByTag(ReloadTag), TEXT("No reload")));
	}

	/** Runs in every frame. The rifle fires at most one round per frame. */
	void WatchCounter()
	{
		const int32 Shown = GetMagazineInHand(GuestSurvivor.Get());
		if (Shown != LastShown && Shown != LastShown - 1)
		{
			Jumps += FString::Printf(TEXT("%d to %d, "), LastShown, Shown);
		}
		LastShown = Shown;
	}

	/** Sets how fast time runs on one machine. 1 is normal. */
	static void SetSpeed(const FState& State, const float Speed)
	{
		State.World->GetWorldSettings()->SetTimeDilation(Speed);
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
