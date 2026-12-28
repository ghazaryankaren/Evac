#include "Stands/EvacStandSubsystem.h"

#include "CommonInputModeTypes.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EvacDebug.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Settings/EvacMapSettings.h"
#include "UObject/UObjectGlobals.h"

namespace EvacStand
{
	const TCHAR* const TimedKey = TEXT("EvacTimed=");
	const TCHAR* const AutoReadyKey = TEXT("EvacAutoReady");
	const TCHAR* const AutoStartKey = TEXT("EvacAutoStart=");

	/** The game's console variable that makes the briefing before the match wait for a key. */
	const TCHAR* const BriefingWaitVariable = TEXT("Evac.Loading.Continue");

	constexpr float SecondsBetweenLooks = 0.1f;

	/** Delay before a client gets ready, and between the host's checks of the number of players, s. */
	constexpr double ReadyDelay = 2.0;
	constexpr double StartPeriod = 1.0;

	static const TCHAR* GetInputModeName(const ECommonInputMode Mode)
	{
		switch (Mode)
		{
		case ECommonInputMode::Menu:
			return TEXT("Menu");
		case ECommonInputMode::Game:
			return TEXT("Game");
		case ECommonInputMode::All:
			return TEXT("All");
		default:
			return TEXT("?");
		}
	}
}

UEvacStandSubsystem* UEvacStandSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = IsValid(GEngine) ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!IsValid(World))
	{
		return nullptr;
	}
	return UGameInstance::GetSubsystem<UEvacStandSubsystem>(World->GetGameInstance());
}

bool UEvacStandSubsystem::IsStandRun()
{
	const TCHAR* CommandLine = FCommandLine::Get();
	return FCString::Stristr(CommandLine, EvacStand::TimedKey) != nullptr
		|| FCString::Stristr(CommandLine, EvacStand::AutoStartKey) != nullptr
		|| FParse::Param(CommandLine, EvacStand::AutoReadyKey);
}

bool UEvacStandSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return IsStandRun() && Super::ShouldCreateSubsystem(Outer);
}

void UEvacStandSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ReadTimedCommands();
	bAutoReady = FParse::Param(FCommandLine::Get(), EvacStand::AutoReadyKey);
	FParse::Value(FCommandLine::Get(), EvacStand::AutoStartKey, AutoStartPlayers);
	LetBriefingGoOn();
	MapLoadedHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UEvacStandSubsystem::OnMapLoaded);
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UEvacStandSubsystem::OnTick),
		EvacStand::SecondsBetweenLooks);
}

void UEvacStandSubsystem::Deinitialize()
{
	FTSTicker::RemoveTicker(TickHandle);
	TickHandle.Reset();
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(MapLoadedHandle);
	TimedCommands.Reset();
	Super::Deinitialize();
}

void UEvacStandSubsystem::ReadTimedCommands()
{
	FString Spec;
	if (!FParse::Value(FCommandLine::Get(), EvacStand::TimedKey, Spec, /*bShouldStopOnSeparator=*/false))
	{
		return;
	}
	TArray<FString> Parts;
	Spec.TrimQuotes().ParseIntoArray(Parts, TEXT(";"));
	for (const FString& Part : Parts)
	{
		FString Map;
		FString Rest;
		FString Seconds;
		FString Command;
		if (Part.Split(TEXT("@"), &Map, &Rest) && Rest.Split(TEXT("@"), &Seconds, &Command))
		{
			TimedCommands.Add({ Map.TrimStartAndEnd(), FCString::Atod(*Seconds), Command.TrimStartAndEnd() });
		}
		else
		{
			UE_LOG(LogEvacDebug, Warning, TEXT("Timed: \"%s\" is not map@seconds@command, left out"), *Part);
		}
	}
	UE_LOG(LogEvacDebug, Log, TEXT("Timed: %d commands from the command line"), TimedCommands.Num());
}

void UEvacStandSubsystem::LetBriefingGoOn() const
{
	// Set by code priority, so that a test's own console command can still make the briefing wait.
	IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(EvacStand::BriefingWaitVariable);
	if (Variable == nullptr)
	{
		UE_LOG(LogEvacDebug, Warning, TEXT("Stand: no variable %s, the briefing may wait for a key"), EvacStand::BriefingWaitVariable);
		return;
	}
	Variable->Set(0, ECVF_SetByCode);
}

void UEvacStandSubsystem::OnMapLoaded(UWorld* World)
{
	if (!IsValid(World))
	{
		return;
	}
	CurrentMap = UWorld::RemovePIEPrefix(World->GetMapName());
	CurrentLoad = ++Loads.FindOrAdd(CurrentMap);
	MapLoadedAt = FPlatformTime::Seconds();
	LobbyJoinedAt = -1.0;
	bReadySent = false;
}

bool UEvacStandSubsystem::IsForCurrentMap(const FTimedCommand& Entry) const
{
	FString Name;
	FString Load;
	if (Entry.Map.Split(TEXT("#"), &Name, &Load))
	{
		return Name == CurrentMap && FCString::Atoi(*Load) == CurrentLoad;
	}
	return Entry.Map == CurrentMap;
}

bool UEvacStandSubsystem::OnTick(const float DeltaSeconds)
{
	const double Since = FPlatformTime::Seconds() - MapLoadedAt;
	for (FTimedCommand& Entry : TimedCommands)
	{
		if (Entry.bDone || CurrentMap.IsEmpty() || Since < Entry.Seconds || !IsForCurrentMap(Entry))
		{
			continue;
		}
		Entry.bDone = true;
		UE_LOG(LogEvacDebug, Log, TEXT("Timed: %s (load %d) at %.1f s: %s"), *CurrentMap, CurrentLoad, Since, *Entry.Command);
		if (Entry.Command == TEXT("where"))
		{
			LogWhere();
		}
		else
		{
			RunCommand(Entry.Command);
		}
	}
	UpdateLobby();
	return true;
}

void UEvacStandSubsystem::UpdateLobby()
{
	if ((AutoStartPlayers <= 0 && !bAutoReady) || !IsLobbyMap())
	{
		return;
	}
	const UGameInstance* Game = GetGameInstance();
	const UWorld* World = IsValid(Game) ? Game->GetWorld() : nullptr;
	const APlayerController* Player = IsValid(World) ? Game->GetFirstLocalPlayerController(World) : nullptr;
	if (!IsValid(Player) || !Player->HasActorBegunPlay())
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	if (LobbyJoinedAt < 0.0)
	{
		LobbyJoinedAt = Now;
		NextStartLook = Now + EvacStand::StartPeriod;
	}
	if (World->GetNetMode() == NM_Client)
	{
		if (bAutoReady && !bReadySent && Now - LobbyJoinedAt >= EvacStand::ReadyDelay)
		{
			bReadySent = true;
			RunCommand(TEXT("EvacReady 1"));
		}
		return;
	}
	if (AutoStartPlayers > 0 && Now >= NextStartLook)
	{
		NextStartLook = Now + EvacStand::StartPeriod;
		const AGameStateBase* Lobby = World->GetGameState();
		if (IsValid(Lobby) && Lobby->PlayerArray.Num() >= AutoStartPlayers)
		{
			RunCommand(TEXT("EvacStart"));
		}
	}
}

bool UEvacStandSubsystem::IsLobbyMap() const
{
	return CurrentMap == FPackageName::GetShortName(UEvacMapSettings::GetLobbyMap());
}

void UEvacStandSubsystem::RunCommand(const FString& Command)
{
	// Deferred commands run through the local player, so the controller's Exec functions and the cheats are found.
	if (IsValid(GEngine))
	{
		GEngine->DeferredCommands.Add(Command);
	}
}

void UEvacStandSubsystem::LogWhere() const
{
	const UGameInstance* Game = GetGameInstance();
	const APlayerController* Player = IsValid(Game) ? Game->GetFirstLocalPlayerController() : nullptr;
	const APawn* Pawn = IsValid(Player) ? Player->GetPawn() : nullptr;
	const ULocalPlayer* Local = IsValid(Player) ? Player->GetLocalPlayer() : nullptr;
	const UCommonUIActionRouterBase* Router = IsValid(Local) ? Local->GetSubsystem<UCommonUIActionRouterBase>() : nullptr;
	const int32 NetMode = IsValid(Player) ? static_cast<int32>(Player->GetNetMode()) : -1;
	const FString Place = IsValid(Pawn) ? Pawn->GetActorLocation().ToCompactString() : FString(TEXT("-"));
	const TCHAR* InputMode = IsValid(Router) ? EvacStand::GetInputModeName(Router->GetActiveInputMode()) : TEXT("-");
	const bool bCursor = IsValid(Player) && Player->ShouldShowMouseCursor();
	UE_LOG(LogEvacDebug, Log, TEXT("Where: map %s (load %d), net mode %d, controller %s, pawn %s at %s, input mode %s, cursor %d"),
		*CurrentMap, CurrentLoad, NetMode, *GetNameSafe(Player), *GetNameSafe(Pawn), *Place, InputMode, bCursor ? 1 : 0);
}
