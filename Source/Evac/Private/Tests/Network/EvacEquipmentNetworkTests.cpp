#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "Characters/EvacSurvivorCharacter.h"
#include "Equipment/EvacInventory.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "UObject/StrongObjectPtr.h"

namespace EvacEquipmentNetworkTests
{
	constexpr int32 FullLossPercent = 100;

	/** Packet loss of a poor connection, percent. On both machines, on top of the lag. */
	constexpr int32 PoorLossPercent = 5;

	/** Minimum number of alternating draw and holster requests, sent faster than the answers arrive. */
	constexpr int32 LeastRequests = 21;

	/** Delay between requests, game time, s. */
	constexpr double RequestPause = 0.1;

	/**
	 * Upper limit for the requests, game time, s. The guest goes on until each machine has lost a packet, which takes a fraction
	 * of a second: with one packet per frame, even at 10 frames per second, the chance of losing nothing for this long is below
	 * one in a hundred million.
	 */
	constexpr double LongestRequests = 40.0;
}

/**
 * The owner predicts drawing a weapon and numbers its request; the server answers with the number and its state. A request in
 * flight keeps older server states out, and if its answer is lost, the server's state is taken after a while.
 */
TEST_CLASS_WITH_BASE_AND_FLAGS(EquipmentProtocol, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	/** Strong, to survive the garbage collection when a map loads. */
	TStrongObjectPtr<UEvacWeaponDefinition> Rifle;

	TWeakObjectPtr<UEvacEquipmentComponent> ServerEquipment;
	TWeakObjectPtr<UEvacEquipmentComponent> GuestEquipment;
	int32 RiflePlace = INDEX_NONE;
	int32 ServerMagazine = 0;
	int32 ServerSpare = 0;

	/**
	 * How many times the weapon in the guest's hands has changed since the draw. Counted by the equipment's own event, so that a
	 * weapon holstered and drawn again within one frame counts too. Shared, because the event may outlive the test.
	 */
	TSharedRef<int32> HandChanges = MakeShared<int32>(0);

	/** The guest's world times, s. */
	double DrawTime = 0.0;
	double AnswerTime = 0.0;
	double FallbackTime = 0.0;
	double FirstRequestTime = 0.0;
	double LastRequestTime = 0.0;

	int32 RequestsSent = 0;

	BEFORE_EACH()
	{
		TEvacNetworkTest::Setup();
		Rifle.Reset(LoadObject<UEvacWeaponDefinition>(nullptr, RiflePath));
		ASSERT_THAT(IsNotNull(Rifle.Get(), TEXT("No rifle asset")));
	}

	/** Under lag the guest holds the predicted rifle until the answer, then has the same numbers as the server. */
	TEST_METHOD(DrawUnderLagEndsInServerState)
	{
		GiveGuestHolsteredRifle();
		Network
			.ThenGuest(TEXT("The guest draws"), [this](FState& State)
			{
				DrawOnGuest(State);
			})
			.UntilServer(TEXT("The server draws"), [this](FState& State)
			{
				return IsRifleInHand(ServerEquipment.Get());
			})
			.ThenServer(TEXT("The server changes the numbers"), [this](FState& State)
			{
				AddAmmoBoxOnServer();
			});
		AwaitAnswerOnGuest();
	}

	/**
	 * The server changes the numbers while the guest's request is in flight. That state reaches the guest before the answer, is
	 * older than the request, and must not empty the predicted hands. The answer then brings the change as well.
	 */
	TEST_METHOD(ServerChangeOnTheWayKeepsPrediction)
	{
		GiveGuestHolsteredRifle();
		Network
			.ThenGuest(TEXT("The guest draws"), [this](FState& State)
			{
				DrawOnGuest(State);
			})
			// One frame later, long before the request arrives after 75 ms.
			.ThenServer(TEXT("The server changes the numbers first"), [this](FState& State)
			{
				ASSERT_THAT(IsFalse(IsRifleInHand(ServerEquipment.Get()), TEXT("The request came before the change")));
				AddAmmoBoxOnServer();
			})
			.UntilServer(TEXT("The server draws"), [this](FState& State)
			{
				return IsRifleInHand(ServerEquipment.Get());
			});
		AwaitAnswerOnGuest();
	}

	/**
	 * Everything that the server sends is lost. After the wait the guest takes the last state it received, and later the server's
	 * real one.
	 */
	TEST_METHOD(LostAnswerFallsBackToServerState)
	{
		GiveGuestHolsteredRifle();
		Network
			.ThenServer(TEXT("Everything the server sends is lost"), [this](FState& State)
			{
				SetLoss(State, EvacEquipmentNetworkTests::FullLossPercent);
			})
			.ThenGuest(TEXT("The guest draws"), [this](FState& State)
			{
				DrawOnGuest(State);
			})
			// Proves that the request got through and only the answer is lost.
			.UntilServer(TEXT("The server draws"), [this](FState& State)
			{
				return IsRifleInHand(ServerEquipment.Get());
			})
			// The hands are empty in the last state that the guest has from the server.
			.UntilGuest(TEXT("The guest stops waiting"), [this](FState& State)
			{
				return HasGuestFallenBack(State);
			})
			.ThenGuest(TEXT("Not before the wait ended"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(FallbackTime - DrawTime >= FEvacFollowRules::AnswerTimeout,
					FString::Printf(TEXT("The guest gave up after %.2f s"), FallbackTime - DrawTime)));
			})
			.ThenServer(TEXT("The network comes back"), [this](FState& State)
			{
				SetLoss(State, 0);
			})
			.UntilGuest(TEXT("The guest holds what the server drew"), [this](FState& State)
			{
				return IsRifleInHand(GuestEquipment.Get());
			});
	}

	/**
	 * A poor connection loses packets from both machines while the guest keeps drawing and holstering the rifle. The guest's
	 * hands do only what it requested, and in the end both machines have the same weapon in hand and the same numbers.
	 */
	TEST_METHOD(ManyRequestsUnderLossEndInServerState)
	{
		GiveGuestHolsteredRifle();
		Network
			.ThenServer(TEXT("The server loses packets"), [this](FState& State)
			{
				SetLoss(State, EvacEquipmentNetworkTests::PoorLossPercent);
			})
			.ThenGuest(TEXT("The guest loses packets"), [this](FState& State)
			{
				SetLoss(State, EvacEquipmentNetworkTests::PoorLossPercent);
			})
			.ThenGuest(TEXT("The guest starts to draw and put away"), [this](FState& State)
			{
				WatchHands();
				FirstRequestTime = State.World->GetTimeSeconds();
			})
			.UntilGuest(TEXT("The guest draws and puts away until each machine has lost a packet"), [this](FState& State)
			{
				return HasSentAllRequests(State);
			}, EvacEquipmentNetworkTests::LongestRequests + FEvacMapNetworkComponent::StepSeconds)
			.ThenServer(TEXT("The server changes the numbers"), [this](FState& State)
			{
				AddAmmoBoxOnServer();
			})
			.UntilGuest(TEXT("The guest has the server's numbers, the rifle in hand"), [this](FState& State)
			{
				return HasSettled(State, IsRifleInHand(ServerEquipment.Get()) && HasServerNumbersOnGuest(State));
			})
			.ThenServer(TEXT("By the last answer, and the hands changed only when asked"), [this](FState& State)
			{
				CheckAnsweredUnderLoss();
			});
	}

	/** After a gas can or a ride the same weapon returns to the hands, even if it was moved to another place in the meantime. */
	TEST_METHOD(MovedWeaponComesBackToHands)
	{
		GiveGuestHolsteredRifle();
		Network.ThenServer(TEXT("The rifle moves while the hands are busy, and comes back to them"), [this](FState& State)
		{
			MoveRifleAndTakeItBack();
		});
	}

	void MoveRifleAndTakeItBack()
	{
		ServerEquipment->RequestPlace(RiflePlace);
		ServerEquipment->PutWeaponAway();
		for (int32 Place = 0; Place < FEvacInventory::NumPlaces && ServerEquipment->FindPlace(Rifle.Get()) == RiflePlace; ++Place)
		{
			ServerEquipment->RequestSwapPlaces(RiflePlace, Place);
		}
		ASSERT_THAT(IsTrue(ServerEquipment->FindPlace(Rifle.Get()) != RiflePlace, TEXT("The rifle has only one place")));
		ServerEquipment->RestoreWeaponInHand();
		ASSERT_THAT(IsTrue(ServerEquipment->GetActiveWeapon() == Rifle.Get(), TEXT("The rifle is not in the hands")));
	}

	void GiveGuestHolsteredRifle()
	{
		FindSurvivors();
		Network
			.UntilGuest(TEXT("The guest's survivor on its machine"), [this](FState& State)
			{
				return FindGuestEquipment(State);
			})
			.ThenServer(TEXT("The server gives the rifle, put away"), [this](FState& State)
			{
				GiveRifleOnServer();
			})
			.UntilGuest(TEXT("The guest has it put away"), [this](FState& State)
			{
				return IsRifleHolstered(GuestEquipment.Get());
			});
	}

	/**
	 * The guest gets the server's numbers from its answer, not by giving up the wait, and holds the rifle the whole time. Both
	 * times are in the guest's game time, like the wait itself; the real time of a step says nothing about it.
	 */
	void AwaitAnswerOnGuest()
	{
		Network
			.UntilGuest(TEXT("The guest has the server's numbers"), [this](FState& State)
			{
				return HasServerNumbersOnGuest(State);
			})
			.ThenGuest(TEXT("By the answer, the rifle in hand all the while"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(AnswerTime - DrawTime < FEvacFollowRules::AnswerTimeout,
					FString::Printf(TEXT("The guest had the numbers after %.2f s, when it gives up waiting"), AnswerTime - DrawTime)));
				ASSERT_THAT(AreEqual(0, *HandChanges, TEXT("The guest's hands let the rifle go before the answer")));
			});
	}

	bool FindGuestEquipment(const FState& State)
	{
		const AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
		GuestEquipment = IsValid(Guest) ? Guest->GetEquipment() : nullptr;
		return GuestEquipment.IsValid();
	}

	/** With a full magazine and no spare rounds, so that an ammo box changes the numbers no matter what the rifle's data says. */
	void GiveRifleOnServer()
	{
		ASSERT_THAT(IsTrue(ServerGuest.IsValid(), TEXT("The guest's survivor on the server is gone")));
		ServerEquipment = ServerGuest->GetEquipment();
		FEvacWeaponRounds Rounds;
		Rounds.Magazine = Rifle->MagazineSize;
		int32 SpareLeft = 0;
		ASSERT_THAT(IsTrue(ServerEquipment->TakeFromFloor(Rifle.Get(), Rounds, SpareLeft), TEXT("The rifle was not taken")));
		ServerEquipment->Holster();
		RiflePlace = ServerEquipment->FindPlace(Rifle.Get());
	}

	void DrawOnGuest(const FState& State)
	{
		ASSERT_THAT(IsTrue(GuestEquipment.IsValid(), TEXT("The guest's equipment is gone")));
		GuestEquipment->RequestPlace(RiflePlace);
		DrawTime = State.World->GetTimeSeconds();
		ASSERT_THAT(IsTrue(IsRifleInHand(GuestEquipment.Get()), TEXT("Drawing is not predicted")));
		WatchHands();
	}

	/** Counts the changes in the guest's hands from now on. */
	void WatchHands()
	{
		ASSERT_THAT(IsTrue(GuestEquipment.IsValid(), TEXT("The guest's equipment is gone")));
		*HandChanges = 0;
		GuestEquipment->OnActiveWeaponChanged.AddLambda([Changes = HandChanges]()
		{
			++*Changes;
		});
	}

	/**
	 * Polled. Sends the next request once the pause is over. The last one draws the rifle, and by then each machine must have
	 * lost a packet, because a test without a loss would prove nothing.
	 */
	bool HasSentAllRequests(const FState& State)
	{
		const double Now = State.World->GetTimeSeconds();
		if (!GuestEquipment.IsValid() || Now < LastRequestTime + EvacEquipmentNetworkTests::RequestPause)
		{
			return false;
		}
		if (Now - FirstRequestTime > EvacEquipmentNetworkTests::LongestRequests)
		{
			TestRunner->AddError(TEXT("No packet of one of the machines was lost, the emulation of the network does not work"));
			return true;
		}
		LastRequestTime = Now;
		// If the rifle is already in hand, this holsters it.
		GuestEquipment->RequestPlace(RiflePlace);
		++RequestsSent;
		const UNetConnection* Server = State.World->GetNetDriver()->ServerConnection;
		const bool bEachLostPacket = IsValid(Server) && Server->InTotalPacketsLost > 0 && Server->OutTotalPacketsLost > 0;
		const bool bDrawn = IsRifleInHand(GuestEquipment.Get());
		return RequestsSent >= EvacEquipmentNetworkTests::LeastRequests && bDrawn && bEachLostPacket;
	}

	void CheckAnsweredUnderLoss()
	{
		ASSERT_THAT(IsTrue(AnswerTime - LastRequestTime < FEvacFollowRules::AnswerTimeout,
			FString::Printf(TEXT("The guest had the numbers %.2f s after the last request"), AnswerTime - LastRequestTime)));
		ASSERT_THAT(AreEqual(RequestsSent, *HandChanges, TEXT("The guest's hands changed without a request")));
	}

	void AddAmmoBoxOnServer()
	{
		ASSERT_THAT(IsTrue(ServerEquipment.IsValid(), TEXT("The guest's equipment on the server is gone")));
		const int32 SpareBefore = ServerEquipment->GetSpareRounds(Rifle->AmmoType);
		ServerEquipment->TakeAmmoBox();
		ServerMagazine = ServerEquipment->GetMagazineAt(RiflePlace);
		ServerSpare = ServerEquipment->GetSpareRounds(Rifle->AmmoType);
		// If the numbers did not change, the guest would match the server without ever taking its answer.
		ASSERT_THAT(IsTrue(ServerSpare != SpareBefore, TEXT("The box changed nothing")));
	}

	/** Polled. Also records the time. */
	bool HasServerNumbersOnGuest(const FState& State)
	{
		AnswerTime = State.World->GetTimeSeconds();
		if (!IsRifleInHand(GuestEquipment.Get()))
		{
			return false;
		}
		const bool bSameMagazine = GuestEquipment->GetMagazineAt(RiflePlace) == ServerMagazine;
		return bSameMagazine && GuestEquipment->GetSpareRounds(Rifle->AmmoType) == ServerSpare;
	}

	/** Polled. Also records the time. */
	bool HasGuestFallenBack(const FState& State)
	{
		FallbackTime = State.World->GetTimeSeconds();
		return IsRifleHolstered(GuestEquipment.Get());
	}

	bool IsRifleInHand(const UEvacEquipmentComponent* Equipment) const
	{
		return IsValid(Equipment) && RiflePlace != INDEX_NONE && Equipment->GetActivePlace() == RiflePlace;
	}

	bool IsRifleHolstered(const UEvacEquipmentComponent* Equipment) const
	{
		const bool bCarried = IsValid(Equipment) && RiflePlace != INDEX_NONE && Equipment->FindPlace(Rifle.Get()) == RiflePlace;
		return bCarried && Equipment->GetActivePlace() == INDEX_NONE;
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
