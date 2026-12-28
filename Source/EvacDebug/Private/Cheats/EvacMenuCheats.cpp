#include "Cheats/EvacMenuCheats.h"

#include "CommonInputSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EvacDebug.h"
#include "Frontend/EvacFrontendHUD.h"
#include "Frontend/EvacLobbyPlayerController.h"
#include "Frontend/EvacLocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Online/EvacSessionSubsystem.h"
#include "TimerManager.h"
#include "UI/Common/EvacRootLayoutWidget.h"
#include "UI/Frontend/EvacJoinScreenWidget.h"
#include "UI/Frontend/EvacLobbyScreenWidget.h"
#include "UI/Frontend/EvacMainMenuScreenWidget.h"

namespace EvacMenuCheats
{
	/** How many times EvacJoinLan searches, and the delay after a search that found nothing, s. */
	constexpr int32 MaxTries = 10;
	constexpr float RetrySeconds = 2.f;

	/** The games that EvacFakeGames shows, as in the reference picture of the join screen. */
	static TArray<FEvacFoundGame> MakeFakeGames(const int32 Count)
	{
		const FEvacFoundGame Games[] = { { TEXT("Survivor"), 12, INDEX_NONE }, { TEXT("Mike"), 48, INDEX_NONE } };
		TArray<FEvacFoundGame> Shown;
		for (int32 Index = 0; Index < FMath::Min<int32>(Count, UE_ARRAY_COUNT(Games)); ++Index)
		{
			Shown.Add(Games[Index]);
		}
		return Shown;
	}
}

void UEvacMenuCheats::EvacHost()
{
	if (UEvacSessionSubsystem* Sessions = GetSessions())
	{
		Sessions->HostGame();
	}
}

void UEvacMenuCheats::EvacJoin(const FString& Address)
{
	if (UEvacSessionSubsystem* Sessions = GetSessions())
	{
		Sessions->JoinByAddress(Address);
	}
}

void UEvacMenuCheats::EvacJoinLan()
{
	UEvacSessionSubsystem* Sessions = GetSessions();
	if (!IsValid(Sessions))
	{
		return;
	}
	LanTries = 0;
	Sessions->OnGamesFound.Remove(LanGamesFoundHandle);
	LanGamesFoundHandle = Sessions->OnGamesFound.AddUObject(this, &UEvacMenuCheats::OnLanGamesFound);
	LookForLanGames();
}

void UEvacMenuCheats::LookForLanGames()
{
	if (UEvacSessionSubsystem* Sessions = GetSessions())
	{
		Sessions->FindLanGames();
	}
}

void UEvacMenuCheats::OnLanGamesFound()
{
	UEvacSessionSubsystem* Sessions = GetSessions();
	if (!IsValid(Sessions))
	{
		return;
	}
	if (!Sessions->GetFoundGames().IsEmpty())
	{
		Sessions->OnGamesFound.Remove(LanGamesFoundHandle);
		UE_LOG(LogEvacDebug, Log, TEXT("Menu: joining %s found on the local network"), *Sessions->GetFoundGames()[0].HostName);
		Sessions->JoinFoundGame(0);
	}
	else if (++LanTries < EvacMenuCheats::MaxTries && IsValid(GetWorld()))
	{
		UE_LOG(LogEvacDebug, Log, TEXT("Menu: no game on the local network yet, looking again"));
		GetWorld()->GetTimerManager().SetTimer(LanTimerHandle, this, &UEvacMenuCheats::LookForLanGames, EvacMenuCheats::RetrySeconds,
			/*InbLoop=*/false);
	}
	else
	{
		Sessions->OnGamesFound.Remove(LanGamesFoundHandle);
		UE_LOG(LogEvacDebug, Warning, TEXT("Menu: no game on the local network after %d searches"), LanTries);
	}
}

void UEvacMenuCheats::EvacOpenJoin()
{
	if (UEvacMainMenuScreenWidget* Menu = FindMainMenu(TEXT("EvacOpenJoin")))
	{
		Menu->OpenJoinScreen();
	}
}

void UEvacMenuCheats::EvacOpenSettings()
{
	if (UEvacMainMenuScreenWidget* Menu = FindMainMenu(TEXT("EvacOpenSettings")))
	{
		Menu->OpenSettingsScreen();
	}
}

void UEvacMenuCheats::EvacFakeGames(int32 Count)
{
	UEvacSessionSubsystem* Sessions = GetSessions();
	if (!IsValid(Sessions))
	{
		return;
	}
	Sessions->OnGamesFound.Remove(FakeGamesFoundHandle);
	FakeGamesFoundHandle.Reset();
	FakeGameCount = Count;
	if (Count < 0)
	{
		return;
	}
	FakeGamesFoundHandle = Sessions->OnGamesFound.AddUObject(this, &UEvacMenuCheats::OnGamesFoundWhileFaking);
	ShowFakeGames();
}

void UEvacMenuCheats::OnGamesFoundWhileFaking()
{
	if (!bShowingFakeGames)
	{
		ShowFakeGames();
	}
}

void UEvacMenuCheats::ShowFakeGames()
{
	if (UEvacSessionSubsystem* Sessions = GetSessions())
	{
		// The game broadcasts the list it is given, and this object receives that broadcast too.
		TGuardValue<bool> Showing(bShowingFakeGames, true);
		Sessions->ShowFoundGames(EvacMenuCheats::MakeFakeGames(FakeGameCount));
	}
}

void UEvacMenuCheats::EvacJoiningToast()
{
	if (UEvacJoinScreenWidget* Join = UEvacRootLayoutWidget::GetFrontScreen<UEvacJoinScreenWidget>(GetLayout()))
	{
		Join->ShowJoining();
	}
	else
	{
		UE_LOG(LogEvacDebug, Warning, TEXT("EvacJoiningToast does nothing: the join screen is not in front"));
	}
}

void UEvacMenuCheats::EvacConnectionLost()
{
	if (UEvacSessionSubsystem* Sessions = GetSessions())
	{
		Sessions->SetMenuMessage(UEvacSessionSubsystem::GetConnectionLostMessage());
	}
}

void UEvacMenuCheats::EvacGamepadHints()
{
	const APlayerController* PlayerController = GetPlayerController();
	const ULocalPlayer* LocalPlayer = IsValid(PlayerController) ? PlayerController->GetLocalPlayer() : nullptr;
	if (UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(LocalPlayer))
	{
		Input->SetCurrentInputType(ECommonInputType::Gamepad);
	}
}

void UEvacMenuCheats::EvacFocusName()
{
	if (UEvacMainMenuScreenWidget* Menu = FindMainMenu(TEXT("EvacFocusName")))
	{
		Menu->FocusName();
	}
}

void UEvacMenuCheats::EvacName(const FString& Name)
{
	const APlayerController* Player = GetPlayerController();
	if (UEvacLocalPlayer* LocalPlayer = IsValid(Player) ? Cast<UEvacLocalPlayer>(Player->GetLocalPlayer()) : nullptr)
	{
		LocalPlayer->SetNameForThisRun(Name);
	}
}

void UEvacMenuCheats::EvacPick(int32 Index)
{
	if (AEvacLobbyPlayerController* Lobby = FindLobbyPlayer(TEXT("EvacPick")))
	{
		Lobby->ServerChooseSurvivor(Index);
	}
}

void UEvacMenuCheats::EvacReady(bool bReady)
{
	if (AEvacLobbyPlayerController* Lobby = FindLobbyPlayer(TEXT("EvacReady")))
	{
		Lobby->ServerSetReady(bReady);
	}
}

void UEvacMenuCheats::EvacStart()
{
	if (AEvacLobbyPlayerController* Lobby = FindLobbyPlayer(TEXT("EvacStart")))
	{
		Lobby->ServerStartGame();
	}
}

void UEvacMenuCheats::EvacLeave()
{
	if (UEvacSessionSubsystem* Sessions = GetSessions())
	{
		Sessions->LeaveToMainMenu();
	}
}

void UEvacMenuCheats::EvacFocusCard(int32 Index)
{
	if (UEvacLobbyScreenWidget* Screen = UEvacRootLayoutWidget::GetFrontScreen<UEvacLobbyScreenWidget>(GetLayout()))
	{
		Screen->FocusCard(Index);
	}
	else
	{
		UE_LOG(LogEvacDebug, Warning, TEXT("EvacFocusCard does nothing: the lobby is not in front"));
	}
}

void UEvacMenuCheats::RemovedFromCheatManager_Implementation()
{
	if (UEvacSessionSubsystem* Sessions = GetSessions())
	{
		Sessions->OnGamesFound.Remove(LanGamesFoundHandle);
		Sessions->OnGamesFound.Remove(FakeGamesFoundHandle);
	}
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LanTimerHandle);
	}
	Super::RemovedFromCheatManager_Implementation();
}

AEvacLobbyPlayerController* UEvacMenuCheats::FindLobbyPlayer(const TCHAR* Command) const
{
	AEvacLobbyPlayerController* Lobby = Cast<AEvacLobbyPlayerController>(GetPlayerController());
	if (!IsValid(Lobby))
	{
		UE_LOG(LogEvacDebug, Warning, TEXT("%s does nothing: %s is not in the lobby"), Command, *GetNameSafe(GetPlayerController()));
	}
	return Lobby;
}

UEvacMainMenuScreenWidget* UEvacMenuCheats::FindMainMenu(const TCHAR* Command) const
{
	UEvacMainMenuScreenWidget* MainMenu = UEvacRootLayoutWidget::GetFrontScreen<UEvacMainMenuScreenWidget>(GetLayout());
	if (!IsValid(MainMenu))
	{
		UE_LOG(LogEvacDebug, Warning, TEXT("%s does nothing: the main menu is not in front"), Command);
	}
	return MainMenu;
}

const UEvacRootLayoutWidget* UEvacMenuCheats::GetLayout() const
{
	const AEvacFrontendHUD* Frontend = AEvacFrontendHUD::Get(GetPlayerController());
	return IsValid(Frontend) ? Frontend->GetLayout() : nullptr;
}

UEvacSessionSubsystem* UEvacMenuCheats::GetSessions() const
{
	return UEvacSessionSubsystem::Get(GetPlayerController());
}
