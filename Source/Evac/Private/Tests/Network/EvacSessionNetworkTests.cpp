#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "Characters/EvacSurvivorCharacter.h"
#include "Components/TextBlock.h"
#include "Editor/EditorEngine.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetDriver.h"
#include "Engine/PendingNetGame.h"
#include "Engine/World.h"
#include "EvacGameSession.h"
#include "Frontend/EvacLobbyGameState.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "Online/EvacSessionSubsystem.h"
#include "Settings/EvacMapSettings.h"
#include "UObject/Package.h"
#include "UObject/UObjectIterator.h"

namespace EvacSessionNetworkTests
{
	/** The game is for the host and one guest. */
	constexpr int32 Players = 2;

	/** On the gym floor away from the player starts, where no survivor stands on their own. */
	const FVector2D FarSpot(-1500.0, 1500.0);

	/** Time for the third machine to start and, if it is let in, to load the map, s. */
	constexpr double JoinSeconds = 60.0;

	/** What the player reads in the main menu, in the texts' source language. */
	const TCHAR* const GameFullText = TEXT("That game is full.");
}

/** What the tests of refusing a third player have in common, wherever the host is. */
template <typename InDerivedType, typename InAsserterType>
struct TEvacThirdPlayerTest : public TEvacNetworkTest<InDerivedType, InAsserterType>
{
	using FBase = TEvacNetworkTest<InDerivedType, InAsserterType>;
	using FState = typename FBase::FState;
	using FBase::Assert;
	using FBase::Network;

	/** The host's first answer to the third player, empty until it has refused one. Shared with the handler on the engine. */
	TSharedRef<FString> Refusal = MakeShared<FString>();
	FDelegateHandle NetworkFailureHandle;

	AFTER_EACH()
	{
		GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
	}

	/** The third machine tries to join until the host has answered. */
	void JoinAsThird()
	{
		Network
			.ThenServer(TEXT("A third machine joins"), [this](FState& State)
			{
				ListenForRefusal();
				GEditor->RequestLateJoin();
			})
			.UntilServer(TEXT("The third player is refused or let in"), [this](FState& State)
			{
				return !Refusal->IsEmpty() || State.World->GetNumPlayerControllers() > EvacSessionNetworkTests::Players;
			}, EvacSessionNetworkTests::JoinSeconds)
			.ThenServer(TEXT("Refused because the game is full"), [this](FState& State)
			{
				CheckRefusedAsFull(State);
			})
			.UntilServer(TEXT("The third player's menu says that the game is full"), [](FState& State)
			{
				return IsShownInMenu(EvacSessionNetworkTests::GameFullText);
			});
	}

	/** The refusal may reach the third machine before it has a world, so listen on the engine, not on a world. */
	void ListenForRefusal()
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddLambda([Reason = Refusal](UWorld* World, UNetDriver* NetDriver,
			const ENetworkFailure::Type FailureType, const FString& ErrorString)
		{
			// After a refusal the engine may also report the closed connection.
			if (Reason->IsEmpty())
			{
				*Reason = ErrorString;
			}
		});
	}

	void CheckRefusedAsFull(const FState& State)
	{
		const int32 Playing = State.World->GetNumPlayerControllers();
		ASSERT_THAT(AreEqual(EvacSessionNetworkTests::Players, Playing, TEXT("The third player got in")));
		// The menu uses this code to tell the player that the game is full.
		ASSERT_THAT(AreEqual(FString(AEvacGameSession::GameFullError), *Refusal, TEXT("Refused for another reason")));
	}

	/** Only the third machine is in the main menu, so its text can be searched for without filtering by machine. */
	static bool IsShownInMenu(const TCHAR* Text)
	{
		for (TObjectIterator<UTextBlock> Block; Block; ++Block)
		{
			if (Block->GetText().ToString() == Text)
			{
				return true;
			}
		}
		return false;
	}
};

TEST_CLASS_WITH_BASE_AND_FLAGS(Session, TEXT("EvacNet"), TEvacThirdPlayerTest, NetworkTestContext)
{
	FVector FarLocation = FVector::ZeroVector;
	FDelegateHandle PreLoginHandle;

	/** Without a lobby the game mode assigns the survivors: one each, and the guest sees both. */
	TEST_METHOD(EachPlayerGetsOwnSurvivor)
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("Two survivors, not one twice"), [this](FState& State)
			{
				CheckTwoSurvivors();
			})
			.UntilGuest(TEXT("The guest plays its survivor and sees the host's"), [this](FState& State)
			{
				return SeesBothSurvivors(State);
			});
	}

	/** No one can join a running match as a third player, and the two in it play on. */
	TEST_METHOD(ThirdPlayerIsTurnedAway)
	{
		// The engine logs every refused connection as an error.
		TestRunner->AddExpectedErrorPlain(TEXT("FailureType = PendingConnectionFailure"), EAutomationExpectedErrorFlags::Contains,
			/*Occurrences=*/ 1);
		FindSurvivors();
		JoinAsThird();
		CheckBothPlayOn();
	}

	/**
	 * Two machines join at the same moment, and there is one place. The later one has passed the host's first check of the places
	 * and is refused at the second, with its world loaded. The closed connection that the engine reports after that does not
	 * clear the reason from the menu.
	 */
	TEST_METHOD(ThirdPlayerIsTurnedAwayAtTheDoor)
	{
		TestRunner->AddExpectedErrorPlain(TEXT("FailureType = FailureReceived"), EAutomationExpectedErrorFlags::Contains,
			/*Occurrences=*/ 1);
		TestRunner->AddExpectedErrorPlain(TEXT("FailureType = ConnectionLost"), EAutomationExpectedErrorFlags::Contains,
			/*Occurrences=*/ 1);
		TestCommandBuilder.OnTearDown(TEXT("No more changes to the places"), [this]()
		{
			FGameModeEvents::OnGameModePreLoginEvent().Remove(PreLoginHandle);
		});
		FindSurvivors();
		Network.ThenServer(TEXT("One place is free until the third player has passed the first look"), [this](FState& State)
		{
			FreePlaceUntilFirstLook(State);
		});
		JoinAsThird();
		CheckBothPlayOn();
	}

	void CheckTwoSurvivors()
	{
		ASSERT_THAT(IsTrue(ServerHost.IsValid() && ServerGuest.IsValid(), TEXT("A survivor is gone")));
		ASSERT_THAT(IsNotNull(ServerHost->GetSurvivor(), TEXT("The host plays nobody")));
		ASSERT_THAT(IsNotNull(ServerGuest->GetSurvivor(), TEXT("The guest plays nobody")));
		ASSERT_THAT(IsTrue(ServerHost->GetSurvivor() != ServerGuest->GetSurvivor(), TEXT("Both play the same survivor")));
	}

	/** The engine broadcasts the event after its first check, whatever the result. */
	void FreePlaceUntilFirstLook(const FState& State)
	{
		AGameSession* Session = State.World->GetAuthGameMode()->GameSession;
		ASSERT_THAT(IsNotNull(Session, TEXT("The match has no session")));
		Session->MaxPlayers = EvacSessionNetworkTests::Players + 1;
		PreLoginHandle = FGameModeEvents::OnGameModePreLoginEvent().AddWeakLambda(Session, [Session](AGameModeBase* GameMode,
			const FUniqueNetIdRepl& NewPlayer, FString& ErrorMessage)
		{
			Session->MaxPlayers = EvacSessionNetworkTests::Players;
		});
	}

	void CheckBothPlayOn()
	{
		Network
			.ThenServer(TEXT("The server puts the guest elsewhere"), [this](FState& State)
			{
				PutGuestFarAway();
			})
			.UntilGuest(TEXT("The guest still plays its survivor and is there"), [this](FState& State)
			{
				const AEvacSurvivorCharacter* Own = FindOwnSurvivor(State);
				return SeesBothSurvivors(State) && IsAt(Own, FarLocation);
			});
	}

	void PutGuestFarAway()
	{
		ASSERT_THAT(IsTrue(ServerHost.IsValid() && ServerGuest.IsValid(), TEXT("A survivor is gone")));
		ASSERT_THAT(IsTrue(ServerHost->IsPlayerControlled(), TEXT("The host lost their survivor")));
		ASSERT_THAT(IsTrue(ServerGuest->IsPlayerControlled(), TEXT("The guest lost their survivor")));
		FarLocation = PlaceAt(ServerGuest.Get(), EvacSessionNetworkTests::FarSpot);
	}

	bool SeesBothSurvivors(const FState& State) const
	{
		const AEvacSurvivorCharacter* Own = FindOwnSurvivor(State);
		const AEvacSurvivorCharacter* GuestCopy = FindCopy(State.World, ServerGuest);
		const AEvacSurvivorCharacter* HostCopy = FindCopy(State.World, ServerHost);
		if (!IsValid(Own) || !IsValid(HostCopy) || !ServerHost.IsValid() || !ServerGuest.IsValid())
		{
			return false;
		}
		// The data assets are shared by every world in the process, so they can be compared across machines.
		const bool bOwnIsGuest = Own == GuestCopy && Own->GetSurvivor() == ServerGuest->GetSurvivor();
		return bOwnIsGuest && HostCopy->GetSurvivor() == ServerHost->GetSurvivor();
	}
};

TEST_CLASS_WITH_BASE_AND_FLAGS(Lobby, TEXT("EvacNet"), TEvacThirdPlayerTest, NetworkTestContext)
{
	virtual const TCHAR* GetMapPackage() const override
	{
		return TEXT("/Game/Evac/Maps/L_Lobby");
	}

	/** The lobby has its own game mode, but the same session limits its places. */
	TEST_METHOD(ThirdPlayerIsTurnedAway)
	{
		TestRunner->AddExpectedErrorPlain(TEXT("FailureType = PendingConnectionFailure"), EAutomationExpectedErrorFlags::Contains,
			/*Occurrences=*/ 1);
		JoinAsThird();
		Network.UntilGuest(TEXT("The guest is still in the lobby, with the host alone"), [](FState& State)
		{
			const AEvacLobbyGameState* LobbyState = State.World->GetGameState<AEvacLobbyGameState>();
			return IsValid(LobbyState) && LobbyState->PlayerArray.Num() == EvacSessionNetworkTests::Players;
		});
	}

	/**
	 * The third player tries again from the open menu. Canceled tries leave them in it. After the one that is refused, the menu that
	 * loads in its place says why.
	 */
	TEST_METHOD(ThirdPlayerCallsOffAndTriesAgain)
	{
		// The first try and the last one. A canceled try does not count as a failure.
		TestRunner->AddExpectedErrorPlain(TEXT("FailureType = PendingConnectionFailure"), EAutomationExpectedErrorFlags::Contains,
			/*Occurrences=*/ 2);
		JoinAsThird();
		Network
			.ThenServer(TEXT("The third player is in the main menu"), [this](FState& State)
			{
				FindThird(State);
			})
			.ThenServer(TEXT("A try is called off before the engine sets out"), [this](FState& State)
			{
				JoinFromMenu();
				CallOff();
			})
			.ThenServer(TEXT("Another try"), [this](FState& State)
			{
				JoinFromMenu();
			})
			.UntilServer(TEXT("It is on its way"), [this](FState& State)
			{
				return IsThirdConnecting();
			})
			.ThenServer(TEXT("It is called off on its way"), [this](FState& State)
			{
				CallOff();
			})
			.UntilServer(TEXT("The third player stays in the same menu"), [this](FState& State)
			{
				return HasSettled(State, !IsThirdConnecting() && ThirdMenu.IsValid() && ThirdSessions->GetWorld() == ThirdMenu.Get());
			})
			.ThenServer(TEXT("The last try"), [this](FState& State)
			{
				JoinFromMenu();
			})
			.UntilServer(TEXT("The next menu says that the game is full"), [this](FState& State)
			{
				// The previous menu said so too, but it is gone together with its world.
				return !ThirdMenu.IsValid() && IsShownInMenu(EvacSessionNetworkTests::GameFullText);
			}, EvacSessionNetworkTests::JoinSeconds);
	}

	TWeakObjectPtr<UEvacSessionSubsystem> ThirdSessions;

	/** The world of the main menu that the third player joins from. */
	TWeakObjectPtr<UWorld> ThirdMenu;

	FString HostAddress;

	/** The third machine is the only one in the main menu. */
	void FindThird(const FState& State)
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* World = Context.World();
			if (IsValid(World) && UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) == UEvacMapSettings::GetMainMenuMap())
			{
				ThirdMenu = World;
				ThirdSessions = UEvacSessionSubsystem::Get(World);
			}
		}
		// "0.0.0.0:17777": the play session picks the port.
		FString Port;
		State.World->GetNetDriver()->LowLevelGetNetworkNumber().Split(TEXT(":"), nullptr, &Port, ESearchCase::CaseSensitive,
			ESearchDir::FromEnd);
		HostAddress = TEXT("127.0.0.1:") + Port;
	}

	void JoinFromMenu()
	{
		ASSERT_THAT(IsTrue(ThirdSessions.IsValid(), TEXT("No machine is in the main menu")));
		ThirdSessions->JoinByAddress(HostAddress);
		ASSERT_THAT(IsTrue(ThirdSessions->IsJoining(), TEXT("The joining did not begin")));
	}

	void CallOff()
	{
		ASSERT_THAT(IsTrue(ThirdSessions.IsValid(), TEXT("No machine is in the main menu")));
		ThirdSessions->CancelJoin();
		ASSERT_THAT(IsFalse(ThirdSessions->IsJoining(), TEXT("The joining goes on")));
	}

	bool IsThirdConnecting() const
	{
		const FWorldContext* Context = ThirdSessions.IsValid() ? ThirdSessions->GetGameInstance()->GetWorldContext() : nullptr;
		return Context != nullptr && IsValid(Context->PendingNetGame);
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
