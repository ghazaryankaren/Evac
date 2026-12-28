#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "Characters/EvacSurvivorCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace EvacRelevancyNetworkTests
{
	/** Beyond the 150 m within which the engine replicates a pawn by default, cm. */
	constexpr double FarDistance = 40000.0;

	/** Longer than the 5 s without relevancy after which the engine destroys the guest's copy (RelevantTimeout), game time, s. */
	constexpr double TimeoutSeconds = 7.0;
}

/** The guest's machine keeps the host's survivor where the engine would drop it, because the guest's HUD shows the teammate. */
TEST_CLASS_WITH_BASE_AND_FLAGS(Relevancy, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	FVector HostLocation = FVector::ZeroVector;

	/** The server's world time when the host went out of sight, s. */
	double GoneTime = 0.0;

	TEST_METHOD(GuestKnowsHostFarAway)
	{
		FindSurvivors();
		Network.ThenServer(TEXT("The host far away"), [this](FState& State)
		{
			PutHostFarAway(State);
		});
		CheckGuestStillKnowsHost();
	}

	TEST_METHOD(GuestKnowsHiddenHost)
	{
		FindSurvivors();
		Network.ThenServer(TEXT("The host hidden, as in a seat of the helicopter"), [this](FState& State)
		{
			HideHost(State);
		});
		CheckGuestStillKnowsHost();
	}

	void PutHostFarAway(const FState& State)
	{
		ASSERT_THAT(IsTrue(ServerHost.IsValid(), TEXT("The host's survivor is gone")));
		// There is no floor out there.
		ServerHost->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		HostLocation = PlaceAt(ServerHost.Get(), FVector2D(EvacRelevancyNetworkTests::FarDistance, 0.0));
		GoneTime = State.World->GetTimeSeconds();
	}

	void HideHost(const FState& State)
	{
		ASSERT_THAT(IsTrue(ServerHost.IsValid(), TEXT("The host's survivor is gone")));
		ServerHost->SetActorHiddenInGame(true);
		ServerHost->SetActorEnableCollision(false);
		// Without collision the floor would not hold the survivor.
		ServerHost->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		HostLocation = ServerHost->GetActorLocation();
		GoneTime = State.World->GetTimeSeconds();
	}

	void CheckGuestStillKnowsHost()
	{
		Network
			.UntilServer(TEXT("Longer than the engine keeps what is out of sight"), [this](FState& State)
			{
				return State.World->GetTimeSeconds() > GoneTime + EvacRelevancyNetworkTests::TimeoutSeconds;
			})
			.ThenGuest(TEXT("The guest still has the host, in the right place"), [this](FState& State)
			{
				CheckCopyOfHost(State);
			});
	}

	void CheckCopyOfHost(const FState& State)
	{
		const AEvacSurvivorCharacter* Copy = FindCopy(State.World, ServerHost);
		ASSERT_THAT(IsNotNull(Copy, TEXT("The guest's machine has no host any more")));
		ASSERT_THAT(IsTrue(IsAt(Copy, HostLocation), TEXT("The guest's machine has the host in another place")));
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
