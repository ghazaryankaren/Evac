#include "Online/EvacSessionSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/NetDriver.h"
#include "Engine/PendingNetGame.h"
#include "Engine/World.h"
#include "Evac.h"
#include "EvacGameSession.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "Settings/EvacMapSettings.h"
#include "Settings/EvacUserSettings.h"

#define LOCTEXT_NAMESPACE "EvacSession"

namespace EvacSessionSubsystem
{
	/** Session setting with the host's player name, which the game list shows instead of the computer's name. */
	const FName HostNameKey(TEXT("EvacHostName"));

	/** Sessions are created and joined as this computer's first player. */
	constexpr int32 FirstLocalUser = 0;

	constexpr int32 MaxFoundGames = 20;
}

FText UEvacSessionSubsystem::GetConnectionLostMessage()
{
	return LOCTEXT("ConnectionLost", "The connection to the game was lost: the host left or the network failed.");
}

UEvacSessionSubsystem* UEvacSessionSubsystem::Get(const UObject* WorldContext)
{
	return UGameInstance::GetSubsystem<UEvacSessionSubsystem>(UGameplayStatics::GetGameInstance(WorldContext));
}

void UEvacSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (IsValid(GEngine))
	{
		GEngine->OnNetworkFailure().AddUObject(this, &UEvacSessionSubsystem::OnNetworkFailure);
		GEngine->OnTravelFailure().AddUObject(this, &UEvacSessionSubsystem::OnTravelFailure);
	}
}

void UEvacSessionSubsystem::Deinitialize()
{
	if (IsValid(GEngine))
	{
		GEngine->OnNetworkFailure().RemoveAll(this);
		GEngine->OnTravelFailure().RemoveAll(this);
	}
	Super::Deinitialize();
}

IOnlineSessionPtr UEvacSessionSubsystem::GetSessions() const
{
	const IOnlineSubsystem* Subsystem = Online::GetSubsystem(GetWorld());
	return Subsystem != nullptr ? Subsystem->GetSessionInterface() : nullptr;
}

void UEvacSessionSubsystem::EndSession() const
{
	const IOnlineSessionPtr Sessions = GetSessions();
	if (Sessions.IsValid() && Sessions->GetNamedSession(NAME_GameSession) != nullptr)
	{
		Sessions->DestroySession(NAME_GameSession);
	}
}

void UEvacSessionSubsystem::OpenLobby() const
{
	UGameplayStatics::OpenLevel(GetWorld(), FName(*UEvacMapSettings::GetLobbyMap()), /*bAbsolute=*/true, TEXT("listen"));
}

void UEvacSessionSubsystem::HostGame()
{
	// The engine keeps joining through a map change, which would pull the player out of their own lobby.
	CancelJoin();
	const IOnlineSessionPtr Sessions = GetSessions();
	if (Sessions.IsValid())
	{
		// A session left over from an earlier game would block the new one.
		EndSession();
		FOnlineSessionSettings Settings;
		Settings.NumPublicConnections = GetDefault<AEvacGameSession>()->MaxPlayers;
		Settings.bIsLANMatch = true;
		Settings.bShouldAdvertise = true;
		Settings.bAllowJoinInProgress = true;
		Settings.bUsesPresence = false;
		Settings.bUseLobbiesIfAvailable = false;
		const ULocalPlayer* Host = GetGameInstance()->GetFirstGamePlayer();
		const FString HostName = IsValid(Host) ? Host->GetNickname() : UEvacUserSettings::GetDefaultPlayerName();
		Settings.Set(EvacSessionSubsystem::HostNameKey, HostName, EOnlineDataAdvertisementType::ViaOnlineService);
		CreateHandle = Sessions->AddOnCreateSessionCompleteDelegate_Handle(
			FOnCreateSessionCompleteDelegate::CreateUObject(this, &UEvacSessionSubsystem::OnCreateSessionComplete));
		// Calls OnCreateSessionComplete even when it fails right away.
		Sessions->CreateSession(EvacSessionSubsystem::FirstLocalUser, NAME_GameSession, Settings);
		return;
	}
	UE_LOG(LogEvac, Warning, TEXT("Menu: no online sessions, the lobby is joined by address only"));
	OpenLobby();
}

void UEvacSessionSubsystem::OnCreateSessionComplete(const FName SessionName, const bool bWasSuccessful)
{
	if (const IOnlineSessionPtr Sessions = GetSessions())
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
	}
	if (bWasSuccessful)
	{
		UE_LOG(LogEvac, Log, TEXT("Menu: hosting, session %s created"), *SessionName.ToString());
	}
	else
	{
		UE_LOG(LogEvac, Warning, TEXT("Menu: session %s was not created, the lobby is joined by address only"), *SessionName.ToString());
	}
	OpenLobby();
}

void UEvacSessionSubsystem::FindLanGames()
{
	if (bSearching)
	{
		UE_LOG(LogEvac, Log, TEXT("Menu: a search for games is still on, its end answers this request too"));
		return;
	}
	const IOnlineSessionPtr Sessions = GetSessions();
	FoundGames.Reset();
	bSearchFailed = !Sessions.IsValid();
	if (bSearchFailed)
	{
		UE_LOG(LogEvac, Warning, TEXT("Menu: no search for games: no online sessions"));
		OnGamesFound.Broadcast();
		return;
	}
	Search = MakeShared<FOnlineSessionSearch>();
	Search->bIsLanQuery = true;
	Search->MaxSearchResults = EvacSessionSubsystem::MaxFoundGames;
	FindHandle = Sessions->AddOnFindSessionsCompleteDelegate_Handle(
		FOnFindSessionsCompleteDelegate::CreateUObject(this, &UEvacSessionSubsystem::OnFindSessionsComplete));
	bSearching = Sessions->FindSessions(EvacSessionSubsystem::FirstLocalUser, Search.ToSharedRef());
	if (!bSearching)
	{
		UE_LOG(LogEvac, Warning, TEXT("Menu: the search for games on the local network did not start"));
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
		// The null subsystem keeps a search that failed immediately and silently ignores all later ones. It releases the search only if it
		// is canceled while in progress.
		Search->SearchState = EOnlineAsyncTaskState::InProgress;
		Sessions->CancelFindSessions();
		bSearchFailed = true;
		OnGamesFound.Broadcast();
	}
}

void UEvacSessionSubsystem::OnFindSessionsComplete(const bool bWasSuccessful)
{
	bSearching = false;
	bSearchFailed = !bWasSuccessful;
	if (bSearchFailed)
	{
		UE_LOG(LogEvac, Warning, TEXT("Menu: the search for games on the local network failed"));
	}
	if (const IOnlineSessionPtr Sessions = GetSessions())
	{
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
	}
	TArray<FEvacFoundGame> Games;
	if (Search.IsValid())
	{
		for (int32 Index = 0; Index < Search->SearchResults.Num(); ++Index)
		{
			const FOnlineSessionSearchResult& Result = Search->SearchResults[Index];
			FEvacFoundGame Game;
			// The name the host typed in the main menu, or their computer's name if the session has none.
			if (!Result.Session.SessionSettings.Get(EvacSessionSubsystem::HostNameKey, Game.HostName) || Game.HostName.IsEmpty())
			{
				Game.HostName = Result.Session.OwningUserName;
			}
			Game.PingMs = Result.PingInMs;
			Game.SearchIndex = Index;
			Games.Add(Game);
		}
	}
	ShowFoundGames(MoveTemp(Games));
}

void UEvacSessionSubsystem::ShowFoundGames(TArray<FEvacFoundGame>&& Games)
{
	FoundGames = MoveTemp(Games);
	OnGamesFound.Broadcast();
}

void UEvacSessionSubsystem::JoinFoundGame(const int32 Index)
{
	const IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions.IsValid()
		|| !Search.IsValid()
		|| !FoundGames.IsValidIndex(Index)
		|| !Search->SearchResults.IsValidIndex(FoundGames[Index].SearchIndex))
	{
		UE_LOG(LogEvac, Warning, TEXT("Menu: found game %d of %d cannot be joined"), Index, FoundGames.Num());
		SetMenuMessage(LOCTEXT("JoinFailed", "Could not join that game."));
		return;
	}
	EndSession();
	JoinHandle = Sessions->AddOnJoinSessionCompleteDelegate_Handle(
		FOnJoinSessionCompleteDelegate::CreateUObject(this, &UEvacSessionSubsystem::OnJoinSessionComplete));
	const FOnlineSessionSearchResult& Found = Search->SearchResults[FoundGames[Index].SearchIndex];
	// Calls OnJoinSessionComplete even when it fails right away.
	Sessions->JoinSession(EvacSessionSubsystem::FirstLocalUser, NAME_GameSession, Found);
}

void UEvacSessionSubsystem::OnJoinSessionComplete(const FName SessionName, const EOnJoinSessionCompleteResult::Type Result)
{
	const IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions.IsValid())
	{
		return;
	}
	Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
	FString Address;
	if (Result == EOnJoinSessionCompleteResult::Success && Sessions->GetResolvedConnectString(SessionName, Address))
	{
		JoinByAddress(Address);
		return;
	}
	UE_LOG(LogEvac, Warning, TEXT("Menu: could not join session %s: %s"), *SessionName.ToString(), LexToString(Result));
	SetMenuMessage(LOCTEXT("JoinFailed", "Could not join that game."));
}

FString UEvacSessionSubsystem::GetJoinUrl(const FString& Address)
{
	const FString Typed = Address.TrimStartAndEnd();
	for (const TCHAR Each : Typed)
	{
		// Any other character would start a map name or its options, or is a typo: "192,168,0,10".
		if (!FChar::IsAlnum(Each) && FCString::Strchr(TEXT("-_.:[]"), Each) == nullptr)
		{
			return FString();
		}
	}
	// Without the protocol and a port, the engine would look for a map with the computer's name.
	FString Text = FURL::UrlConfig.DefaultProtocol + TEXT("://") + Typed;
	if (!Typed.Contains(TEXT(":")))
	{
		Text += FString::Printf(TEXT(":%d"), FURL::UrlConfig.DefaultPort);
	}
	const FURL Url(/*Base=*/nullptr, *Text, TRAVEL_Absolute);
	const bool bHasHost = Url.Valid && !Url.IsLocalInternal();
	const bool bHasPort = Url.Port > 0 && Url.Port <= MAX_uint16;
	if (!bHasHost || !bHasPort)
	{
		return FString();
	}
	return Text;
}

void UEvacSessionSubsystem::JoinByAddress(const FString& Address)
{
	APlayerController* Player = GetGameInstance()->GetFirstLocalPlayerController();
	const FString Trimmed = Address.TrimStartAndEnd();
	const FString Url = GetJoinUrl(Trimmed);
	if (!IsValid(Player) || Url.IsEmpty())
	{
		UE_LOG(LogEvac, Warning, TEXT("Menu: \"%s\" cannot be joined, player %s"), *Address, *GetNameSafe(Player));
		FText Reason = LOCTEXT("BadAddress", "This does not look like an address. Example: 192.168.1.20");
		if (Trimmed.IsEmpty())
		{
			Reason = LOCTEXT("NoAddress", "Type the address of the game first.");
		}
		else if (!IsValid(Player))
		{
			Reason = LOCTEXT("JoinFailed", "Could not join that game.");
		}
		SetMenuMessage(Reason);
		return;
	}
	UE_LOG(LogEvac, Log, TEXT("Menu: joining the game at %s"), *Trimmed);
	JoinUrl = Url;
	Player->ClientTravel(JoinUrl, TRAVEL_Absolute);
}

bool UEvacSessionSubsystem::IsJoining() const
{
	const FWorldContext* Context = GetGameInstance()->GetWorldContext();
	if (Context == nullptr)
	{
		return false;
	}
	const bool bAboutToSetOut = !JoinUrl.IsEmpty() && Context->TravelURL == JoinUrl;
	return bAboutToSetOut || IsValid(Context->PendingNetGame);
}

void UEvacSessionSubsystem::CancelJoin()
{
	if (!IsJoining())
	{
		return;
	}
	UE_LOG(LogEvac, Log, TEXT("Menu: joining canceled"));
	FWorldContext* Context = GetGameInstance()->GetWorldContext();
	if (Context->TravelURL == JoinUrl)
	{
		// The engine starts the travel on its next tick, and CancelPending only cancels one that has already started.
		Context->TravelURL.Reset();
	}
	GEngine->CancelPending(GetWorld());
	EndSession();
}

void UEvacSessionSubsystem::LeaveToMainMenu()
{
	UE_LOG(LogEvac, Log, TEXT("Menu: leaving to the main menu"));
	EndSession();
	// Without "listen" the host's game ends for the guests too, and their main menu tells them so.
	UGameplayStatics::OpenLevel(GetWorld(), FName(*UEvacMapSettings::GetMainMenuMap()));
}

FText UEvacSessionSubsystem::TakeMenuMessage()
{
	FText Message = MenuMessage;
	MenuMessage = FText::GetEmpty();
	return Message;
}

void UEvacSessionSubsystem::SetMenuMessage(const FText& Message)
{
	MenuMessage = Message;
	// An open menu shows it right away. Otherwise the next main menu picks it up.
	OnMenuMessage.Broadcast();
}

void UEvacSessionSubsystem::OnNetworkFailure(UWorld* World, UNetDriver* NetDriver, const ENetworkFailure::Type FailureType,
	const FString& ErrorString)
{
	// The engine notifies every game instance in the process, and in the editor two players share one process. A failed join has
	// no world: its driver belongs to the pending game of one world context.
	const FWorldContext* Context = IsValid(World)
		? GEngine->GetWorldContextFromWorld(World)
		: GEngine->GetWorldContextFromPendingNetGameNetDriver(NetDriver);
	if (Context == nullptr || Context->OwningGameInstance != GetGameInstance())
	{
		return;
	}
	UE_LOG(LogEvac, Warning, TEXT("Menu: network failure %s: %s"), ENetworkFailure::ToString(FailureType), *ErrorString);

	const bool bOwnConnection = IsValid(NetDriver) && NetDriver->ServerConnection != nullptr;
	if (!bOwnConnection)
	{
		// On the host, a failure of one guest's connection keeps the session: the guest can find the game again and take their
		// survivor back from the bot. The session ends only if the host can no longer listen.
		const bool bListenFailed = FailureType == ENetworkFailure::NetDriverListenFailure
			|| FailureType == ENetworkFailure::NetDriverCreateFailure;
		if (bListenFailed)
		{
			EndSession();
		}
		return;
	}
	// The engine now loads the main menu, even if one is already open. The reason waits for the new menu, so OnMenuMessage is not
	// broadcast: the open menu would take the message and show it for a single frame.
	if (ErrorString == AEvacGameSession::GameFullError)
	{
		// The host checks for a free slot twice: before the player loads the map and when they enter it.
		MenuMessage = LOCTEXT("GameFull", "That game is full.");
	}
	else if (!IsValid(World))
	{
		// The host refused the join or it timed out.
		MenuMessage = LOCTEXT("JoinFailed", "Could not join that game.");
	}
	else if (MenuMessage.IsEmpty())
	{
		// A refusal also closes the connection, which the engine reports next. Keep the first reason.
		MenuMessage = GetConnectionLostMessage();
	}
	EndSession();
}

void UEvacSessionSubsystem::OnTravelFailure(UWorld* World, const ETravelFailure::Type FailureType, const FString& ErrorString)
{
	if (IsValid(World) && World->GetGameInstance() != GetGameInstance())
	{
		// Another player's game in the same editor process.
		return;
	}
	UE_LOG(LogEvac, Warning, TEXT("Menu: travel failure %s: %s"), ETravelFailure::ToString(FailureType), *ErrorString);
	// ErrorString comes from the engine in English only, and the engine can report one failure twice, the second time without a reason.
	MenuMessage = LOCTEXT("JoinFailed", "Could not join that game.");
}

#undef LOCTEXT_NAMESPACE
