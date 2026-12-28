#include "UI/Frontend/EvacLobbyScreenWidget.h"

#include "Characters/EvacSurvivorDefinition.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EvacPlayerState.h"
#include "EvacUIText.h"
#include "Frontend/EvacLobbyGameState.h"
#include "Frontend/EvacLobbyPlayerController.h"
#include "GameFramework/PlayerController.h"
#include "Online/EvacSessionSubsystem.h"
#include "UI/Common/EvacButtonWidget.h"
#include "UI/Common/EvacHintButtonWidget.h"
#include "UI/Common/EvacMenuStyle.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Frontend/EvacSurvivorCardWidget.h"

#define LOCTEXT_NAMESPACE "EvacMenu"

void UEvacLobbyScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BindButtons();
}

void UEvacLobbyScreenWidget::BindButtons()
{
	ReadyButton->SetLabel(LOCTEXT("GetReady", "Press when ready"));
	ReadyButton->SetIcon(NotReadyIcon);
	ReadyButton->OnClicked().AddUObject(this, &UEvacLobbyScreenWidget::OnReadyClicked);

	StartButton->SetLabel(LOCTEXT("Start", "Start game"));
	StartButton->OnClicked().AddUObject(this, &UEvacLobbyScreenWidget::OnStartClicked);

	LeaveButton->SetLabel(UE_EVAC_UI_TEXT("Hint.Back"));
	LeaveButton->OnClicked().AddUObject(this, &UEvacLobbyScreenWidget::HandleBackAction);
	int32 Index = 0;
	for (UEvacSurvivorCardWidget* Card : { SurvivorCard0.Get(), SurvivorCard1.Get() })
	{
		if (IsValid(Card))
		{
			Card->OnClicked().AddWeakLambda(this, [this, Index]()
			{
				Choose(Index);
			});
		}
		++Index;
	}
}

void UEvacLobbyScreenWidget::OnReadyClicked()
{
	AEvacLobbyPlayerController* Player = GetOwningPlayer<AEvacLobbyPlayerController>();
	const AEvacPlayerState* Own = GetOwningPlayerState<AEvacPlayerState>();
	if (IsValid(Player) && IsValid(Own))
	{
		Player->ServerSetReady(!Own->IsReady());
	}
}

void UEvacLobbyScreenWidget::OnStartClicked()
{
	if (AEvacLobbyPlayerController* Player = GetOwningPlayer<AEvacLobbyPlayerController>())
	{
		Player->ServerStartGame();
	}
}

void UEvacLobbyScreenWidget::SetupHints()
{
	AddBackHint(UE_EVAC_UI_TEXT("Hint.Back"));
	AcceptHintText = UE_EVAC_UI_TEXT("Hint.Select");
	AcceptHint = AddHint(EEvacHintKey::Accept, AcceptHintText);
}

void UEvacLobbyScreenWidget::UpdateAcceptHint()
{
	using UE::Evac::Menu::HasFocus;
	const bool bOnCard = HasFocus(SurvivorCard0) || HasFocus(SurvivorCard1);
	FText Wanted = UE_EVAC_UI_TEXT("Hint.Select");
	if (HasFocus(LeaveButton))
	{
		Wanted = UE_EVAC_UI_TEXT("Hint.Back");
	}
	else if (!bOnCard && HasFocus(StartButton))
	{
		Wanted = LOCTEXT("Start", "Start game");
	}
	else if (!bOnCard && HasFocus(ReadyButton))
	{
		const AEvacPlayerState* Own = GetOwningPlayerState<AEvacPlayerState>();
		const bool bReady = IsValid(Own) && Own->IsReady();
		Wanted = bReady ? LOCTEXT("NotReady", "Not ready") : LOCTEXT("Ready", "Ready");
	}
	if (AcceptHint.IsValid() && !Wanted.EqualTo(AcceptHintText))
	{
		AcceptHintText = Wanted;
		AcceptHint->SetHint(EEvacHintKey::Accept, Wanted);
	}
}

bool UEvacLobbyScreenWidget::NativeOnHandleBackAction()
{
	if (UEvacSessionSubsystem* Sessions = UEvacSessionSubsystem::Get(this))
	{
		Sessions->LeaveToMainMenu();
	}
	return true;
}

void UEvacLobbyScreenWidget::Choose(const int32 Index)
{
	if (AEvacLobbyPlayerController* Owner = GetOwningPlayer<AEvacLobbyPlayerController>())
	{
		Owner->ServerChooseSurvivor(Index);
	}
	// On the card, Enter would only pick the same survivor again. On the main button it moves on.
	UEvacButtonWidget* Main = GetMainButton();
	if (Main->GetIsEnabled())
	{
		FocusLater(Main);
	}
}

UEvacButtonWidget* UEvacLobbyScreenWidget::GetMainButton() const
{
	const APlayerController* Player = GetOwningPlayer();
	const bool bHost = IsValid(Player) && Player->HasAuthority();
	return bHost ? StartButton.Get() : ReadyButton.Get();
}

UEvacSurvivorCardWidget* UEvacLobbyScreenWidget::GetCard(const int32 Index) const
{
	switch (Index)
	{
	case 0:
		return SurvivorCard0;
	case 1:
		return SurvivorCard1;
	default:
		return nullptr;
	}
}

UEvacSurvivorCardWidget* UEvacLobbyScreenWidget::GetOwnCard() const
{
	const UWorld* World = GetWorld();
	const AEvacLobbyGameState* Lobby = IsValid(World) ? World->GetGameState<AEvacLobbyGameState>() : nullptr;
	const AEvacPlayerState* Own = GetOwningPlayerState<AEvacPlayerState>();
	if (!IsValid(Lobby) || !IsValid(Own))
	{
		return SurvivorCard0;
	}
	const int32 OwnIndex = Lobby->GetSurvivors().IndexOfByKey(Own->GetChosenSurvivor());
	return OwnIndex == 1 ? SurvivorCard1 : SurvivorCard0;
}

UWidget* UEvacLobbyScreenWidget::NativeGetDesiredFocusTarget() const
{
	// While the main button is disabled the focus waits on the player's own card and not on Back, where Enter would throw the
	// host out to the main menu.
	UEvacButtonWidget* Wanted = GetMainButton();
	return Wanted->GetIsEnabled() ? Wanted : GetOwnCard();
}

void UEvacLobbyScreenWidget::FocusCard(const int32 Index)
{
	UEvacSurvivorCardWidget* Card = Index == 0 ? SurvivorCard0 : SurvivorCard1;
	Card->SetFocus();
}

void UEvacLobbyScreenWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	CheckWaitingFocus();
	if (bLobbyChanged)
	{
		Refresh();
	}
	UpdateAcceptHint();
}

void UEvacLobbyScreenWidget::OnLobbyChanged()
{
	bLobbyChanged = true;
}

void UEvacLobbyScreenWidget::Refresh()
{
	const UWorld* World = GetWorld();
	AEvacLobbyGameState* Lobby = IsValid(World) ? World->GetGameState<AEvacLobbyGameState>() : nullptr;
	const AEvacPlayerState* Own = GetOwningPlayerState<AEvacPlayerState>();
	const APlayerController* Player = GetOwningPlayer();
	if (!IsValid(Lobby) || !IsValid(Own) || !IsValid(Player))
	{
		return;
	}
	bLobbyChanged = false;
	if (!Lobby->OnLobbyChanged.IsBoundToObject(this))
	{
		Lobby->OnLobbyChanged.AddUObject(this, &UEvacLobbyScreenWidget::OnLobbyChanged);
	}
	const TArray<TObjectPtr<const UEvacSurvivorDefinition>>& Survivors = Lobby->GetSurvivors();

	FLobbyNow Now;
	Now.Places = Survivors.Num();
	Now.bHost = Player->HasAuthority();
	Now.Port = GetWorld()->URL.Port;
	Now.bReady = Own->IsReady();
	for (const APlayerState* Each : Lobby->PlayerArray)
	{
		const AEvacPlayerState* EvacState = Cast<AEvacPlayerState>(Each);
		++Now.Players;
		if (IsValid(EvacState) && EvacState != Own && !EvacState->IsReady())
		{
			Now.bOthersReady = false;
		}
	}
	for (int32 Index = 0; Index < Survivors.Num(); ++Index)
	{
		const AEvacPlayerState* Holder = Lobby->FindHolder(Survivors[Index]);
		RefreshCard(Index, Survivors[Index], Holder);
	}
	RefreshStartButton(Now);
	RefreshReadyButton(Now);
	RefreshTexts(Now);
}

bool UEvacLobbyScreenWidget::IsHeldByOwner(const AEvacPlayerState* Holder) const
{
	return IsValid(Holder) && Holder == GetOwningPlayerState<AEvacPlayerState>();
}

void UEvacLobbyScreenWidget::RefreshCard(const int32 Index, const UEvacSurvivorDefinition* Survivor, const AEvacPlayerState* Holder)
{
	UEvacSurvivorCardWidget* Card = GetCard(Index);
	if (!IsValid(Card))
	{
		return;
	}
	const bool bTaken = IsValid(Holder);
	const bool bMine = IsHeldByOwner(Holder);
	// Not just the player's name: below the survivor's name it would read as part of it.
	FText Who = UE_EVAC_UI_TEXT("Lobby.Free");
	if (bTaken)
	{
		Who = FText::Format(UE_EVAC_UI_TEXT("Lobby.PlayedBy"), FText::FromString(Holder->GetPlayerName()));
	}
	UEvacSurvivorCardWidget::FHolder CardHolder;
	CardHolder.bMine = bMine;
	CardHolder.bReady = bTaken && Holder->IsReady();
	CardHolder.bFree = !bTaken;
	CardHolder.bHost = bTaken && Holder->IsHost();
	const FText Name = IsValid(Survivor) ? Survivor->DisplayName : FText::GetEmpty();
	Card->SetCard(Name, Who, CardHolder, IsValid(Survivor) ? Survivor->Portrait.Get() : nullptr);
	// The other player's survivor cannot be picked. The card is not disabled, because Slate would gray it out.
	Card->SetIsInteractionEnabled(!bTaken || bMine);
}

void UEvacLobbyScreenWidget::RefreshStartButton(const FLobbyNow& Now)
{
	StartButton->SetVisibility(Now.bHost ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	const bool bWasEnabled = StartButton->GetIsEnabled();
	if (bWasEnabled && !Now.bOthersReady && UE::Evac::Menu::HasFocus(StartButton))
	{
		GetOwnCard()->SetFocus();
		bFocusLeftStart = true;
	}
	StartButton->SetIsEnabled(Now.bOthersReady);
	if (!bWasEnabled && Now.bOthersReady && bFocusLeftStart)
	{
		StartButton->SetFocus();
		bFocusLeftStart = false;
	}
}

void UEvacLobbyScreenWidget::CheckWaitingFocus()
{
	if (bFocusLeftStart && !UE::Evac::Menu::HasFocus(GetOwnCard()))
	{
		bFocusLeftStart = false;
	}
}

void UEvacLobbyScreenWidget::RefreshReadyButton(const FLobbyNow& Now)
{
	ReadyButton->SetVisibility(Now.bHost ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	// The check mark appears only with the press. Before that it would suggest that the guest is already ready.
	ReadyButton->SetLabel(Now.bReady ? LOCTEXT("ReadyDone", "You are ready") : LOCTEXT("GetReady", "Press when ready"));
	ReadyButton->SetIcon(Now.bReady ? ReadyIcon : NotReadyIcon);
}

void UEvacLobbyScreenWidget::RefreshTexts(const FLobbyNow& Now)
{
	using namespace UE::Evac::Widgets;
	SetText(EyebrowText, Now.bHost ? UE_EVAC_UI_TEXT("Lobby.Host") : UE_EVAC_UI_TEXT("Lobby.Guest"));
	SetText(CountText, FText::Format(INVTEXT("{0} / {1}"), MakeTwoDigits(Now.Players), MakeTwoDigits(Now.Places)));
	SetText(StatusText, GetStatus(Now));
}

FText UEvacLobbyScreenWidget::GetStatus(const FLobbyNow& Now)
{
	if (!Now.bHost)
	{
		return Now.bReady
			? LOCTEXT("WaitHostReady", "Waiting for the host to start the game. Press again if you are not ready.")
			: LOCTEXT("WaitHost", "The host can start the game only after you press the button.");
	}
	if (Now.Players < 2)
	{
		return FText::Format(LOCTEXT("Alone", "Alone: a bot plays the other survivor. Your friend joins at your address, port {0}."),
			FText::AsNumber(Now.Port, &FNumberFormattingOptions::DefaultNoGrouping()));
	}
	return Now.bOthersReady
		? LOCTEXT("AllReady", "Everyone is ready.")
		: LOCTEXT("WaitReady", "Waiting for the other player to get ready.");
}

#if WITH_EDITOR
void UEvacLobbyScreenWidget::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);
	UE::Evac::Widgets::WarnIfNotSet(CompileLog, ReadyIcon, GET_MEMBER_NAME_CHECKED(ThisClass, ReadyIcon));
	UE::Evac::Widgets::WarnIfNotSet(CompileLog, NotReadyIcon, GET_MEMBER_NAME_CHECKED(ThisClass, NotReadyIcon));
}
#endif

#undef LOCTEXT_NAMESPACE
