#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "EvacStandSubsystem.generated.h"

class UWorld;

/**
 * Drives a game from the command line for automated test runs, so that a script can play a packaged game with no one at the
 * controls. Exists only in such a run, that is with at least one of the keys -EvacTimed, -EvacAutoReady or -EvacAutoStart:
 *   -EvacTimed="L_Evac@8@where;L_Evac@9@EvacPauseMenu;L_MainMenu#2@3@where"
 *     Each entry is the short name of a map, the delay after that map has loaded, s, and a console command to run once.
 *     "L_MainMenu#2" means the second load of the map in this process. The command "where" logs the first player's map,
 *     pawn, location, input mode and mouse cursor.
 *   -EvacAutoReady: in the lobby, a client gets ready.
 *   -EvacAutoStart=N: in the lobby, the host starts the match once N players are there.
 * No one presses a key in such a run, so the briefing before the match does not wait for one.
 */
UCLASS()
class UEvacStandSubsystem final : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UEvacStandSubsystem* Get(const UObject* WorldContext);

	/** Whether the command line asks for an automated test run. */
	static bool IsStandRun();

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	struct FTimedCommand
	{
		/** Short name of the map, with "#2" for its second load. */
		FString Map;

		/** Delay after the map has loaded, s. */
		double Seconds = 0.0;
		FString Command;
		bool bDone = false;
	};

	void ReadTimedCommands();
	void LetBriefingGoOn() const;
	void OnMapLoaded(UWorld* World);

	/** Runs the commands whose time has come. Returns true, which keeps the ticker. */
	bool OnTick(const float DeltaSeconds);

	bool IsForCurrentMap(const FTimedCommand& Entry) const;
	void LogWhere() const;

	/** Carries out -EvacAutoReady and -EvacAutoStart in the lobby, through the lobby's own console commands. */
	void UpdateLobby();

	bool IsLobbyMap() const;

	/**
	 * Runs a console command as if the first local player typed it, so that the controller's Exec functions and the cheats get
	 * it.
	 */
	static void RunCommand(const FString& Command);

	TArray<FTimedCommand> TimedCommands;

	/** How many times each map has been loaded, the current map, and which load of it this is. */
	TMap<FString, int32> Loads;
	FString CurrentMap;
	int32 CurrentLoad = 0;

	/** When the current map was loaded, platform time, s. */
	double MapLoadedAt = 0.0;

	/** -EvacAutoStart=N: how many players the host waits for in the lobby. 0 without the key. */
	int32 AutoStartPlayers = 0;
	bool bAutoReady = false;

	/** When this lobby's controller was first seen, and when the host checks the number of players next. Platform time, s. */
	double LobbyJoinedAt = -1.0;
	double NextStartLook = 0.0;

	bool bReadySent = false;

	FTSTicker::FDelegateHandle TickHandle;
	FDelegateHandle MapLoadedHandle;
};
