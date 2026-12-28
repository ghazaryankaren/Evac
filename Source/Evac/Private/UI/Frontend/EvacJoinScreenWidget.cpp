#include "UI/Frontend/EvacJoinScreenWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Evac.h"
#include "EvacUIText.h"
#include "Online/EvacSessionSubsystem.h"
#include "UI/Common/EvacButtonWidget.h"
#include "UI/Common/EvacHintButtonWidget.h"
#include "UI/Common/EvacInputHintsWidget.h"
#include "UI/Common/EvacToastWidget.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Frontend/EvacGameEntryWidget.h"

#define LOCTEXT_NAMESPACE "EvacMenu"

void UEvacJoinScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BindButtons();
}

void UEvacJoinScreenWidget::SetupHints()
{
	if (UEvacInputHintsWidget* Row = GetHints())
	{
		Row->ClearHints();
	}
	AddBackHint(bJoining ? UE_EVAC_UI_TEXT("Hint.Cancel") : UE_EVAC_UI_TEXT("Hint.Back"));
	AddHint(EEvacHintKey::Accept, UE_EVAC_UI_TEXT("Hint.Select"));
}

void UEvacJoinScreenWidget::BindButtons()
{
	JoinAddressButton->SetLabel(LOCTEXT("Join", "Join"));
	JoinAddressButton->OnClicked().AddUObject(this, &UEvacJoinScreenWidget::OnJoinAddressClicked);

	RefreshButton->SetLabel(UE_EVAC_UI_TEXT("Join.Refresh"));
	RefreshButton->OnClicked().AddUObject(this, &UEvacJoinScreenWidget::OnRefreshClicked);

	AddressBox->OnTextCommitted.AddUniqueDynamic(this, &UEvacJoinScreenWidget::OnAddressCommitted);
}

void UEvacJoinScreenWidget::OnAddressCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	if (CommitMethod == ETextCommit::OnEnter)
	{
		FocusLater(JoinAddressButton);
	}
}

void UEvacJoinScreenWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	bFocusTouched = false;
	// CommonUI returns the screen from its pool with the message from the last time it was open.
	ShowMessage(FText::GetEmpty(), EEvacMessageKind::News);
	if (UEvacSessionSubsystem* Sessions = UEvacSessionSubsystem::Get(this))
	{
		if (!Sessions->OnGamesFound.IsBoundToObject(this))
		{
			Sessions->OnGamesFound.AddUObject(this, &UEvacJoinScreenWidget::OnGamesFound);
		}
		if (!Sessions->OnMenuMessage.IsBoundToObject(this))
		{
			Sessions->OnMenuMessage.AddUObject(this, &UEvacJoinScreenWidget::OnMenuMessage);
		}
	}
	OnRefreshClicked();
}

void UEvacJoinScreenWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// The engine has no event for the start of a join, so check it every frame for the hints.
	const UEvacSessionSubsystem* Sessions = UEvacSessionSubsystem::Get(this);
	const bool bJoiningNow = IsValid(Sessions) && Sessions->IsJoining();
	if (bJoiningNow != bJoining)
	{
		bJoining = bJoiningNow;
		if (IsValid(GetHints()))
		{
			SetupHints();
		}
	}
}

bool UEvacJoinScreenWidget::NativeOnHandleBackAction()
{
	UEvacSessionSubsystem* Sessions = UEvacSessionSubsystem::Get(this);
	if (!IsValid(Sessions) || !Sessions->IsJoining())
	{
		return Super::NativeOnHandleBackAction();
	}
	// Done here and not on deactivation: the screen also deactivates after a successful join, in the middle of the travel.
	Sessions->CancelJoin();
	ShowMessage(FText::GetEmpty(), EEvacMessageKind::News);
	return true;
}

void UEvacJoinScreenWidget::NativeDestruct()
{
	if (UEvacSessionSubsystem* Sessions = UEvacSessionSubsystem::Get(this))
	{
		Sessions->OnGamesFound.RemoveAll(this);
		Sessions->OnMenuMessage.RemoveAll(this);
	}
	Super::NativeDestruct();
}

UWidget* UEvacJoinScreenWidget::NativeGetDesiredFocusTarget() const
{
	return AddressBox;
}

UWidget* UEvacJoinScreenWidget::GetFocusAfterClickAway() const
{
	return JoinAddressButton;
}

FReply UEvacJoinScreenWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::Gamepad_FaceButton_Right)
	{
		// The address field would consume Esc for its own selection, but the hint says that Esc goes back. A held key counts once:
		// the press that cancels the join must not close the screen too.
		if (!InKeyEvent.IsRepeat())
		{
			HandleBackAction();
		}
		return FReply::Handled();
	}
	bFocusTouched = true;
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

void UEvacJoinScreenWidget::ShowMessage(const FText& Message, const EEvacMessageKind Kind)
{
	MessageToast->ShowMessage(Message, Kind);
}

void UEvacJoinScreenWidget::ShowJoining()
{
	ShowMessage(LOCTEXT("Joining", "Joining..."), EEvacMessageKind::News);
}

void UEvacJoinScreenWidget::OnMenuMessage()
{
	UEvacSessionSubsystem* Sessions = UEvacSessionSubsystem::Get(this);
	if (IsValid(Sessions) && IsActivated() && Sessions->HasMenuMessage())
	{
		ShowMessage(Sessions->TakeMenuMessage(), EEvacMessageKind::Error);
	}
}

void UEvacJoinScreenWidget::OnJoinAddressClicked()
{
	if (UEvacSessionSubsystem* Sessions = UEvacSessionSubsystem::Get(this))
	{
		ShowJoining();
		Sessions->JoinByAddress(AddressBox->GetText().ToString());
	}
}

void UEvacJoinScreenWidget::OnRefreshClicked()
{
	if (UEvacSessionSubsystem* Sessions = UEvacSessionSubsystem::Get(this))
	{
		// A new search discards the old results, so their rows could no longer be joined.
		GamesBox->ClearChildren();
		GamesStatus->SetText(LOCTEXT("Looking", "Looking for games..."));
		GamesStatus->SetVisibility(ESlateVisibility::HitTestInvisible);
		RefreshButton->SetIsEnabled(false);
		Sessions->FindLanGames();
	}
}

UEvacGameEntryWidget* UEvacJoinScreenWidget::AddGameEntry(const int32 Index, const FEvacFoundGame& Game)
{
	constexpr float EntryGap = 6.f;
	if (!IsValid(GameEntryClass))
	{
		UE_LOG(LogEvac, Error, TEXT("Join: %s names no GameEntryClass, the game of %s is not shown"), *GetName(), *Game.HostName);
		return nullptr;
	}
	UEvacGameEntryWidget* Entry = WidgetTree->ConstructWidget<UEvacGameEntryWidget>(GameEntryClass);
	Entry->SetGame(Game.HostName, Game.PingMs);
	if (UVerticalBoxSlot* EntrySlot = GamesBox->AddChildToVerticalBox(Entry))
	{
		EntrySlot->SetPadding(FMargin(0.f, Index > 0 ? EntryGap : 0.f, 0.f, 0.f));
		EntrySlot->SetHorizontalAlignment(HAlign_Fill);
	}
	Entry->OnClicked().AddWeakLambda(this, [this, Index]()
	{
		if (UEvacSessionSubsystem* Sessions = UEvacSessionSubsystem::Get(this))
		{
			ShowJoining();
			Sessions->JoinFoundGame(Index);
		}
	});
	return Entry;
}

void UEvacJoinScreenWidget::OnGamesFound()
{
	UEvacSessionSubsystem* Sessions = UEvacSessionSubsystem::Get(this);
	if (!IsValid(Sessions))
	{
		return;
	}
	GamesBox->ClearChildren();
	UEvacButtonWidget* FirstGame = nullptr;
	const TArray<FEvacFoundGame>& Games = Sessions->GetFoundGames();
	for (int32 Index = 0; Index < Games.Num(); ++Index)
	{
		UEvacGameEntryWidget* Entry = AddGameEntry(Index, Games[Index]);
		FirstGame = IsValid(FirstGame) ? FirstGame : Entry;
	}
	// With games in the list, the status line takes no space.
	GamesStatus->SetText(Sessions->HasSearchFailed()
			? LOCTEXT("SearchFailed", "The search failed. Try again.")
			: LOCTEXT("NoGames", "No games found"));
	UE::Evac::Widgets::ShowOrCollapse(GamesStatus, Games.IsEmpty());

	RefreshButton->SetIsEnabled(true);
	if (bFocusTouched || !IsActivated())
	{
		return;
	}
	if (IsValid(FirstGame))
	{
		FirstGame->SetFocus();
	}
	else if (ShouldShowFocus())
	{
		// Gamepad only. With a keyboard the player types the address next, so the caret stays in the field.
		RefreshButton->SetFocus();
	}
}

#undef LOCTEXT_NAMESPACE
