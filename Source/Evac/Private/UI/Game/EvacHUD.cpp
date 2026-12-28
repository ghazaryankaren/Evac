#include "UI/Game/EvacHUD.h"

#include "Blueprint/UserWidget.h"
#include "Camera/PlayerCameraManager.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Evac.h"
#include "EvacGameState.h"
#include "EvacPlayerController.h"
#include "EvacUIText.h"
#include "GameFramework/GameModeBase.h"
#include "Loading/EvacPreloadSubsystem.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TimerManager.h"
#include "UI/Common/EvacRootLayoutWidget.h"
#include "UI/Common/EvacUISettings.h"
#include "UI/Frontend/EvacSettingsScreenWidget.h"
#include "UI/Game/EvacGameScreenWidget.h"
#include "UI/Game/EvacGearViewModel.h"
#include "UI/Game/EvacHUDStandIn.h"
#include "UI/Game/EvacHUDWidget.h"
#include "UI/Game/EvacInteractionPromptWidget.h"
#include "UI/Game/EvacInventoryScreenWidget.h"
#include "UI/Game/EvacLeanHintWidget.h"
#include "UI/Game/EvacMarkersViewModel.h"
#include "UI/Game/EvacObjectiveViewModel.h"
#include "UI/Game/EvacPauseScreenWidget.h"
#include "UI/Game/EvacPointerScreenWidget.h"
#include "UI/Game/EvacPromptPresenter.h"
#include "UI/Game/EvacResultCardWidget.h"
#include "UI/Game/EvacResultsColumns.h"
#include "UI/Game/EvacResultsWidget.h"
#include "UI/Game/EvacVitalsViewModel.h"
#include "Vehicle/EvacVehicle.h"
#include "Vehicle/EvacVehicleSeatsComponent.h"
#include "Waves/EvacHelicopter.h"
#include "World/EvacCharacterSubsystem.h"
#include "World/EvacMissionSubsystem.h"

namespace EvacHUDPeople
{
	/** Returns a survivor other than this one, or null. */
	AEvacSurvivorCharacter* FindTeammate(const AEvacSurvivorCharacter* Survivor)
	{
		if (!IsValid(Survivor))
		{
			return nullptr;
		}
		for (AEvacSurvivorCharacter* Each : AEvacSurvivorCharacter::FindAll(Survivor->GetWorld()))
		{
			if (Each != Survivor)
			{
				return Each;
			}
		}
		return nullptr;
	}

	const AEvacHelicopter* FindHelicopter(const UWorld* World)
	{
		const UEvacMissionSubsystem* Mission = UEvacMissionSubsystem::Get(World);
		return IsValid(Mission) ? Mission->GetHelicopter() : nullptr;
	}
}

AEvacHUD::AEvacHUD()
{
	PrimaryActorTick.bStartWithTickEnabled = false;
}

AEvacHUD* AEvacHUD::Get(const AController* Player)
{
	const APlayerController* Owner = Cast<APlayerController>(Player);
	return IsValid(Owner) ? Owner->GetHUD<AEvacHUD>() : nullptr;
}

AEvacPlayerController* AEvacHUD::GetEvacPlayer() const
{
	return Cast<AEvacPlayerController>(PlayerOwner);
}

void AEvacHUD::BeginPlay()
{
	Super::BeginPlay();

	// The widgets are created once their classes are loaded. Until then the models hold what they will show.
	PromptPresenter = UEvacPromptPresenter::Create(PlayerOwner);
	ObjectiveModel = NewObject<UEvacObjectiveViewModel>(PlayerOwner);
	MarkersModel = NewObject<UEvacMarkersViewModel>(PlayerOwner);
	Gear = NewObject<UEvacGearViewModel>(PlayerOwner);
	// The names tell the two apart in test scripts and in the log.
	UClass* VitalsClass = UEvacVitalsViewModel::StaticClass();
	OwnVitals = NewObject<UEvacVitalsViewModel>(PlayerOwner, MakeUniqueObjectName(PlayerOwner, VitalsClass, TEXT("OwnVitals")));
	TeammateVitals = NewObject<UEvacVitalsViewModel>(PlayerOwner,
		MakeUniqueObjectName(PlayerOwner, VitalsClass, TEXT("TeammateVitals")));
	StartListening();
	UEvacPreloadSubsystem::CallWhenLoaded(this, FSimpleDelegate::CreateUObject(this, &AEvacHUD::CreateWidgets));
}

void AEvacHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopListening();
	GetWorldTimerManager().ClearTimer(InventoryTimerHandle);
	GetWorldTimerManager().ClearTimer(FollowTimerHandle);
	if (IsValid(PromptPresenter))
	{
		PromptPresenter->Follow(nullptr);
	}
	if (IsValid(ObjectiveModel))
	{
		ObjectiveModel->Follow(nullptr);
	}
	if (IsValid(MarkersModel))
	{
		MarkersModel->Follow(nullptr);
	}
	for (UUserWidget* Widget : TArray<UUserWidget*>({ PromptWidget, HUDWidget, LeanHints, Layout }))
	{
		if (IsValid(Widget))
		{
			Widget->RemoveFromParent();
		}
	}
	for (UEvacVitalsViewModel* Vitals : { OwnVitals.Get(), TeammateVitals.Get() })
	{
		if (IsValid(Vitals))
		{
			Vitals->Follow(nullptr);
		}
	}
	if (IsValid(Gear))
	{
		Gear->Follow(PlayerOwner, /*NewSurvivor=*/nullptr);
	}
	Super::EndPlay(EndPlayReason);
}

void AEvacHUD::StartListening()
{
	if (UEvacCharacterSubsystem* Characters = UEvacCharacterSubsystem::Get(this); IsValid(Characters))
	{
		Characters->OnSurvivorsChanged.AddUObject(this, &AEvacHUD::OnSurvivorsChanged);
	}
	// A client does not begin play before the game state has arrived, so there is no need to wait for it.
	if (AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>(); IsValid(GameState))
	{
		GameState->OnMatchPhaseChanged.AddUObject(this, &AEvacHUD::OnMatchPhaseChanged);
	}
	else
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: no game state, the HUD will not tell of the end of the match"), *GetName());
	}
	FGameModeEvents::OnGameModePreLoginEvent().AddUObject(this, &AEvacHUD::OnGuestPreLogin);
	FollowSoon();
}

void AEvacHUD::StopListening()
{
	ListenToSeats(nullptr);
	if (UEvacCharacterSubsystem* Characters = UEvacCharacterSubsystem::Get(this); IsValid(Characters))
	{
		Characters->OnSurvivorsChanged.RemoveAll(this);
	}
	if (AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>(); IsValid(GameState))
	{
		GameState->OnMatchPhaseChanged.RemoveAll(this);
	}
	FGameModeEvents::OnGameModePreLoginEvent().RemoveAll(this);
	if (IsValid(Layout) && IsValid(Layout->GetStack()))
	{
		Layout->GetStack()->OnDisplayedWidgetChanged().RemoveAll(this);
	}
}

void AEvacHUD::ListenToSeats(AEvacVehicle* NewVehicle)
{
	if (DrivenVehicle == NewVehicle)
	{
		return;
	}
	if (const AEvacVehicle* Old = DrivenVehicle.Get(); IsValid(Old))
	{
		Old->GetSeats()->OnDriverChanged.RemoveAll(this);
	}
	DrivenVehicle = NewVehicle;
	if (IsValid(NewVehicle))
	{
		NewVehicle->GetSeats()->OnDriverChanged.AddUObject(this, &AEvacHUD::OnDriverChanged);
	}
}

void AEvacHUD::OnSurvivorsChanged()
{
	FollowSoon();
}

void AEvacHUD::OnDriverChanged()
{
	FollowSoon();
}

void AEvacHUD::OnMatchPhaseChanged(const EEvacMatchPhase NewPhase)
{
	FollowSoon();
}

void AEvacHUD::OnMenuScreenChanged(UCommonActivatableWidget* Screen)
{
	UpdateMenuPause();
}

void AEvacHUD::OnGuestPreLogin(AGameModeBase* GameMode, const FUniqueNetIdRepl& Guest, FString& ErrorMessage)
{
	// The event is shared by the whole process, and in the editor several games can run in one process.
	if (IsValid(GameMode) && GameMode->GetWorld() == GetWorld())
	{
		UpdateMenuPause();
	}
}

void AEvacHUD::CreateWidgets()
{
	if (!IsValid(PlayerOwner))
	{
		return;
	}
	constexpr int32 HUDLayer = -1;
	constexpr int32 LeanHintsLayer = -2;
	const UEvacUISettings* UISettings = GetDefault<UEvacUISettings>();
	if (const TSubclassOf<UEvacInteractionPromptWidget> PromptClass = UEvacUISettings::Resolve(UISettings->PromptWidget))
	{
		PromptWidget = CreateWidget<UEvacInteractionPromptWidget>(PlayerOwner, PromptClass);
		PromptWidget->AddToViewport();
		PromptPresenter->SetWidget(PromptWidget);
	}
	if (const TSubclassOf<UEvacHUDWidget> HUDWidgetClass = UEvacUISettings::Resolve(UISettings->HUDWidget))
	{
		HUDWidget = CreateWidget<UEvacHUDWidget>(PlayerOwner, HUDWidgetClass);
		HUDWidget->AddToViewport(HUDLayer);
		HUDWidget->SetMarkers(MarkersModel);
		ShowModels();
	}
	if (const TSubclassOf<UEvacLeanHintWidget> LeanHintsClass = UEvacUISettings::Resolve(UISettings->LeanHints))
	{
		LeanHints = CreateWidget<UEvacLeanHintWidget>(PlayerOwner, LeanHintsClass);
		LeanHints->AddToViewport(LeanHintsLayer);
	}
	CreateLayout();
	// The match may have ended before there were widgets to show it.
	FollowSoon();
}

void AEvacHUD::CreateLayout()
{
	Layout = UEvacRootLayoutWidget::Create(PlayerOwner);
	if (IsValid(Layout))
	{
		// The screen below all menus gives the game its input and the mouse.
		Layout->PushGame<UEvacGameScreenWidget>();
		if (IsValid(Layout->GetStack()))
		{
			Layout->GetStack()->OnDisplayedWidgetChanged().AddUObject(this, &AEvacHUD::OnMenuScreenChanged);
		}
	}
	else
	{
		UE_LOG(LogEvac, Error, TEXT("%s: no menu layout, neither the menu nor the results will open"), *GetName());
	}
}

void AEvacHUD::ShowModels()
{
	const bool bStandIn = IsValid(StandIn);
	if (IsValid(PromptPresenter))
	{
		PromptPresenter->SetStandIn(bStandIn ? StandIn->GetPrompt() : nullptr);
	}
	if (!IsValid(HUDWidget))
	{
		return;
	}
	if (bStandIn)
	{
		HUDWidget->SetObjective(StandIn->GetObjective());
		HUDWidget->SetVitals(StandIn->GetOwnVitals(), StandIn->GetTeammateVitals());
		HUDWidget->SetGear(StandIn->GetGear());
	}
	else
	{
		HUDWidget->SetObjective(ObjectiveModel);
		HUDWidget->SetVitals(OwnVitals, TeammateVitals);
		HUDWidget->SetGear(Gear);
	}
}

void AEvacHUD::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateFinalFade();
}

void AEvacHUD::FollowSoon()
{
	FTimerManager& Timers = GetWorldTimerManager();
	if (HasActorBegunPlay() && !Timers.TimerExists(FollowTimerHandle))
	{
		FollowTimerHandle = Timers.SetTimerForNextTick(this, &AEvacHUD::FollowSurvivor);
	}
}

void AEvacHUD::SetStandIn(UEvacHUDStandIn* InStandIn)
{
	StandIn = InStandIn;
	ShowModels();
}

const FEvacHUDStill* AEvacHUD::FindStill(const APlayerController* Player)
{
	const AEvacHUD* HUD = Get(Player);
	const bool bStandIn = IsValid(HUD) && IsValid(HUD->StandIn);
	return bStandIn ? &HUD->StandIn->GetStill() : nullptr;
}

void AEvacHUD::UpdateMenuPause()
{
	if (!IsValid(PlayerOwner) || !PlayerOwner->HasAuthority())
	{
		return;
	}
	const bool bHasStack = IsValid(Layout) && IsValid(Layout->GetStack());
	const UCommonActivatableWidget* Top = bHasStack ? Layout->GetStack()->GetActiveWidget() : nullptr;
	const bool bMenu = IsValid(Top) && (Top->IsA<UEvacPauseScreenWidget>() || Top->IsA<UEvacSettingsScreenWidget>());
	const bool bWanted = bMenu && !IsValid(ResultsWidget) && CanMenuPause();
	if (bWanted != bMenuPaused)
	{
		UE_LOG(LogEvac, Log, TEXT("%s: the menu %s the game"), *GetName(), bWanted ? TEXT("stops") : TEXT("gives back"));
		bMenuPaused = bWanted;
		PlayerOwner->SetPause(bWanted);
	}
}

void AEvacHUD::NoteHit(const FVector& From)
{
	if (IsValid(HUDWidget))
	{
		HUDWidget->NoteHit(From);
	}
}

void AEvacHUD::ShowVehicleMessage(const FText& Message)
{
	if (IsValid(PromptPresenter))
	{
		PromptPresenter->ShowRefusal(Message);
	}
}

void AEvacHUD::TogglePauseMenu()
{
	if (!IsValid(Layout) || !IsValid(Layout->GetStack()) || IsValid(ResultsWidget))
	{
		return;
	}
	UCommonActivatableWidget* Top = Layout->GetStack()->GetActiveWidget();
	if (UEvacPauseScreenWidget* PauseScreen = Cast<UEvacPauseScreenWidget>(Top))
	{
		PauseScreen->Close();
		return;
	}
	if (!IsValid(Top))
	{
		Layout->Push<UEvacPauseScreenWidget>(UEvacUISettings::Resolve(GetDefault<UEvacUISettings>()->PauseScreen));
	}
}

void AEvacHUD::ToggleInventory()
{
	if (!IsValid(Layout) || !IsValid(Layout->GetStack()) || IsValid(ResultsWidget))
	{
		return;
	}
	UCommonActivatableWidget* Top = Layout->GetStack()->GetActiveWidget();
	if (UEvacInventoryScreenWidget* Open = Cast<UEvacInventoryScreenWidget>(Top))
	{
		Open->Close();
		return;
	}
	if (!IsValid(Top) && UEvacInventoryScreenWidget::CanShow(PlayerOwner))
	{
		Layout->Push<UEvacInventoryScreenWidget>(UEvacUISettings::Resolve(GetDefault<UEvacUISettings>()->InventoryScreen));
	}
}

void AEvacHUD::OpenInventorySoon()
{
	constexpr float LetGoSeconds = 0.05f;
	GetWorldTimerManager().SetTimer(InventoryTimerHandle, this, &AEvacHUD::ToggleInventory, LetGoSeconds,
		/*InbLoop=*/false);
}

void AEvacHUD::OpenSettings()
{
	if (!IsValid(Layout) || !IsValid(Layout->GetStack()) || IsValid(ResultsWidget))
	{
		return;
	}
	if (!IsValid(Layout->GetStack()->GetActiveWidget()))
	{
		TogglePauseMenu();
	}
	UEvacSettingsScreenWidget::Open(Layout);
}

void AEvacHUD::SetPointerMode(const bool bOn)
{
	if (bOn == IsPointerModeOn() || !IsValid(Layout))
	{
		return;
	}
	if (bOn)
	{
		// On the game stack, below any menu, so an open menu keeps its own input.
		PointerScreen = Layout->PushGame<UEvacPointerScreenWidget>();
	}
	else
	{
		PointerScreen->DeactivateWidget();
		PointerScreen = nullptr;
	}
}

bool AEvacHUD::IsPointerModeOn() const
{
	return IsValid(PointerScreen) && PointerScreen->IsActivated();
}

bool AEvacHUD::IsMenuOpen() const
{
	const bool bHasStack = IsValid(Layout) && IsValid(Layout->GetStack());
	return IsValid(ResultsWidget) || (bHasStack && IsValid(Layout->GetStack()->GetActiveWidget()));
}

bool AEvacHUD::CanMenuPause() const
{
	const UWorld* World = GetWorld();
	AGameModeBase* GameMode = IsValid(World) ? World->GetAuthGameMode() : nullptr;
	if (!IsValid(GameMode) || GameMode->GetNumPlayers() > 1)
	{
		return false;
	}
	const UNetDriver* Driver = World->GetNetDriver();
	return !IsValid(Driver) || Driver->ClientConnections.IsEmpty();
}

float AEvacHUD::GetPromptTop() const
{
	return IsValid(PromptWidget) ? PromptWidget->GetTopFromBottom() : 0.f;
}

void AEvacHUD::PresentResults(const TArray<FEvacResultsColumn>& Columns, const int32 Seconds)
{
	if (IsValid(ResultsWidget) || !IsValid(Layout))
	{
		return;
	}
	// On the menu stack the screen gets the mouse for its button.
	const TSubclassOf<UEvacResultsWidget> ScreenClass = UEvacUISettings::Resolve(GetDefault<UEvacUISettings>()->ResultsScreen);
	ResultsWidget = Layout->Push<UEvacResultsWidget>(ScreenClass);
	if (!IsValid(ResultsWidget))
	{
		UE_LOG(LogEvac, Error, TEXT("%s: the results screen did not open (class %s)"), *GetName(), *GetNameSafe(ScreenClass));
		bResultsFailed = true;
		return;
	}
	constexpr int32 SecondsInMinute = 60;
	const int32 WholeMinutes = Seconds / SecondsInMinute;
	const int32 SecondsLeft = Seconds % SecondsInMinute;
	FNumberFormattingOptions TwoDigits;
	TwoDigits.MinimumIntegralDigits = 2;
	const FText Time = FText::Format(INVTEXT("{0}:{1}"), FText::AsNumber(WholeMinutes, &TwoDigits),
		FText::AsNumber(SecondsLeft, &TwoDigits));

	ResultsWidget->SetResults(UE_EVAC_UI_TEXT("Results.Title"), Time, Columns);
	// The HUD has nothing to show after the match.
	if (IsValid(HUDWidget))
	{
		HUDWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void AEvacHUD::FollowSurvivor()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AEvacHUD::FollowSurvivor);
	const AEvacPlayerController* Player = GetEvacPlayer();
	if (!IsValid(Player))
	{
		return;
	}
	ListenToSeats(Cast<AEvacVehicle>(Player->GetPawn()));
	// Null before the first pawn, and at the wheel until the vehicle knows its driver. The models then keep what they show.
	AEvacSurvivorCharacter* Survivor = Player->GetSurvivorCharacter();
	PromptPresenter->Follow(Survivor);
	if (IsValid(Survivor))
	{
		OwnVitals->Follow(Survivor);
		TeammateVitals->Follow(EvacHUDPeople::FindTeammate(Survivor));
		Gear->Follow(Player, Survivor);
		ObjectiveModel->Follow(Survivor);
		MarkersModel->Follow(Survivor);
	}
	UpdateMatchEnd();
}

void AEvacHUD::UpdateMatchEnd()
{
	const AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>();
	if (!IsValid(GameState))
	{
		return;
	}
	SetActorTickEnabled(GameState->IsDeparting() && !bFinalFade);
	if (GameState->IsMatchOver())
	{
		ShowResults();
	}
	else if (GameState->GetPhase() == EEvacMatchPhase::Departure && IsValid(HUDWidget))
	{
		// The departure is the last shot of the game, and the HUD must not cover it.
		HUDWidget->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void AEvacHUD::ShowResults()
{
	const AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>();
	const AEvacPlayerController* Player = GetEvacPlayer();
	const AEvacSurvivorCharacter* Own = IsValid(Player) ? Player->GetSurvivorCharacter() : nullptr;
	if (IsValid(ResultsWidget) || bResultsFailed || !IsValid(GameState) || !IsValid(Own))
	{
		return;
	}

	const TArray<FEvacResultsColumn> Columns = FEvacResultsColumns::Make(AEvacSurvivorCharacter::FindAll(GetWorld()), Own);
	PresentResults(Columns, FMath::FloorToInt(GameState->GetMatchSeconds()));
}

void AEvacHUD::UpdateFinalFade()
{
	// Shortest fade, s. Keeps the division below away from zero.
	constexpr float ShortestFade = 0.1f;
	APlayerCameraManager* CameraManager = PlayerOwner->PlayerCameraManager;
	const AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>();
	if (bFinalFade || !IsValid(CameraManager) || !IsValid(GameState) || !GameState->IsDeparting())
	{
		return;
	}
	const AEvacHelicopter* Helicopter = EvacHUDPeople::FindHelicopter(GetWorld());
	if (!IsValid(Helicopter))
	{
		return;
	}
	const float Left = Helicopter->GetDepartureSeconds() - GameState->GetDepartureSeconds();
	const float Share = 1.f - FMath::Clamp(Left / FMath::Max(Helicopter->GetFadeSeconds(), ShortestFade), 0.f, 1.f);
	if (Share > 0.f)
	{
		// The fade scales linear light, so squaring it makes it look even to the eye. SmoothStep makes it slow at both ends.
		const float Seen = 1.f - FMath::SmoothStep(0.f, 1.f, Share);
		CameraManager->SetManualCameraFade(1.f - Seen * Seen, FLinearColor::Black, /*bInFadeAudio=*/false);
		bFinalFade = Share >= 1.f;
		SetActorTickEnabled(!bFinalFade);
	}
}
