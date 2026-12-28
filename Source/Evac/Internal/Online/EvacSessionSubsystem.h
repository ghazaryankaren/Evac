#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "EvacSessionSubsystem.generated.h"

class FOnlineSessionSearch;
class UNetDriver;
class UObject;
class UWorld;

struct FEvacFoundGame
{
	/** The host's player name, or their computer's name if the session has none. */
	FString HostName;

	int32 PingMs = 0;

	/** Index in the search results. INDEX_NONE if the game did not come from a search; such a game cannot be joined. */
	int32 SearchIndex = INDEX_NONE;
};

DECLARE_MULTICAST_DELEGATE(FOnGamesFoundDelegate);

/**
 * Hosts, finds and joins games, leaves to the main menu, and keeps the message the main menu shows when a game ends badly.
 *
 * Uses the engine's Null online subsystem, which finds games on the local network and gives their addresses. Hosting works
 * without it too: the game is then a listen server that others join by address.
 */
UCLASS()
class UEvacSessionSubsystem final : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Null if the context has no game instance. */
	EVAC_API static UEvacSessionSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Creates a session and opens the lobby as a listen server. The lobby opens even if the session could not be created. */
	EVAC_API void HostGame();

	/**
	 * Searches the local network. OnGamesFound fires when the search ends, even if it could not start. Does nothing while another search is
	 * running.
	 */
	EVAC_API void FindLanGames();

	/** Replaces the list of found games and broadcasts OnGamesFound. A finished search calls this with its results. */
	EVAC_API void ShowFoundGames(TArray<FEvacFoundGame>&& Games);

	const TArray<FEvacFoundGame>& GetFoundGames() const
	{
		return FoundGames;
	}

	/** The last search did not start or was interrupted, so an empty GetFoundGames does not mean that there are no games. */
	bool HasSearchFailed() const
	{
		return bSearchFailed;
	}

	/** Joins a game by its index in GetFoundGames. Sets the menu message on failure. */
	EVAC_API void JoinFoundGame(const int32 Index);

	/**
	 * Joins the game at an address such as "192.168.1.20" or "192.168.1.20:7777", or by the name of a computer. Anything else only
	 * sets the menu message.
	 */
	EVAC_API void JoinByAddress(const FString& Address);

	/** Returns the travel URL for an address typed by the player, or an empty string if it is not an address. */
	static FString GetJoinUrl(const FString& Address);

	/** Whether a join is in progress and the host has not answered yet. That can take a minute. */
	bool IsJoining() const;

	/** Cancels the join in progress and leaves the player in the menu. Does nothing if there is none. */
	void CancelJoin();

	/** Leaves the game or lobby for the main menu. If the host leaves, the game ends for the guests too. */
	EVAC_API void LeaveToMainMenu();

	/** Returns the message for the player, such as why the last game ended, and clears it. Empty if there is none. */
	FText TakeMenuMessage();

	/** Sets the message and broadcasts OnMenuMessage. */
	EVAC_API void SetMenuMessage(const FText& Message);
	bool HasMenuMessage() const
	{
		return !MenuMessage.IsEmpty();
	}

	EVAC_API static FText GetConnectionLostMessage();

	/** A search has ended and its results are in GetFoundGames. */
	FOnGamesFoundDelegate OnGamesFound;

	/** The menu message was set. An open menu shows it right away. */
	FSimpleMulticastDelegate OnMenuMessage;

private:
	/**
	 * If this player's own connection failed, stores why the game was lost or the join failed and closes the session. The engine
	 * returns the player to the main menu by itself. A guest's failure changes nothing on the host, which closes its session only
	 * if it can no longer listen.
	 */
	void OnNetworkFailure(UWorld* World, UNetDriver* NetDriver, const ENetworkFailure::Type FailureType, const FString& ErrorString);

	/** Stores why the travel failed, for the main menu to show. */
	void OnTravelFailure(UWorld* World, const ETravelFailure::Type FailureType, const FString& ErrorString);

	/** Opens the lobby whether or not the session was created. */
	void OnCreateSessionComplete(const FName SessionName, const bool bWasSuccessful);

	void OnFindSessionsComplete(const bool bWasSuccessful);

	/** Travels to the game whose session was joined. */
	void OnJoinSessionComplete(const FName SessionName, const EOnJoinSessionCompleteResult::Type Result);

	/** Returns the session interface of the online subsystem, or null. */
	IOnlineSessionPtr GetSessions() const;

	/** Closes the current session, if there is one. */
	void EndSession() const;

	/** Opens the lobby as a listen server. */
	void OpenLobby() const;

	/** The last search and its results. */
	TSharedPtr<FOnlineSessionSearch> Search;
	TArray<FEvacFoundGame> FoundGames;
	bool bSearching = false;
	bool bSearchFailed = false;

	FDelegateHandle CreateHandle;
	FDelegateHandle FindHandle;
	FDelegateHandle JoinHandle;

	/** The URL of the last JoinByAddress. Tells that travel apart from travel to a map. */
	FString JoinUrl;

	FText MenuMessage;
};
