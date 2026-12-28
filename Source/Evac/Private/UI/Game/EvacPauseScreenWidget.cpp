#include "UI/Game/EvacPauseScreenWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "EvacUIText.h"
#include "Online/EvacSessionSubsystem.h"
#include "UI/Common/EvacButtonWidget.h"
#include "UI/Common/EvacHintButtonWidget.h"
#include "UI/Common/EvacMenuStyle.h"
#include "UI/Frontend/EvacSettingsScreenWidget.h"
#include "UI/Game/EvacHUD.h"
#include "UI/Game/EvacInventoryScreenWidget.h"

#define LOCTEXT_NAMESPACE "EvacMenu"

UEvacPauseScreenWidget::UEvacPauseScreenWidget()
{
	SetUpAsDialog();
}

void UEvacPauseScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	NoteText = WidgetTree->FindWidget<UTextBlock>(TEXT("HintText"));
	BindButtons();
}

void UEvacPauseScreenWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	RefreshInventoryButton();
	RefreshNote();
}

void UEvacPauseScreenWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (AEvacHUD* HUD = AEvacHUD::Get(GetOwningPlayer()))
	{
		HUD->UpdateMenuPause();
	}
	RefreshInventoryButton();
	RefreshNote();
}

void UEvacPauseScreenWidget::RefreshInventoryButton()
{
	const bool bCanOpen = UEvacInventoryScreenWidget::CanShow(GetOwningPlayer());
	if (InventoryButton->GetIsEnabled() == bCanOpen)
	{
		return;
	}
	if (UE::Evac::Menu::HasFocus(InventoryButton))
	{
		// A disabled button keeps the focus but does not respond to any key.
		FocusLater(ResumeButton);
	}
	InventoryButton->SetIsEnabled(bCanOpen);
}

void UEvacPauseScreenWidget::RefreshNote()
{
	const AEvacHUD* HUD = AEvacHUD::Get(GetOwningPlayer());
	const bool bStands = IsValid(HUD) && HUD->CanMenuPause();
	if (IsValid(NoteText) && (!bNoteSet || bStands != bNoteStands))
	{
		bNoteSet = true;
		bNoteStands = bStands;
		NoteText->SetText(bStands ? UE_EVAC_UI_TEXT("Pause.NoteAlone") : UE_EVAC_UI_TEXT("Pause.Note"));
	}
}

void UEvacPauseScreenWidget::NativeOnDeactivated()
{
	Super::NativeOnDeactivated();
	AEvacHUD* HUD = bOpensInventory ? AEvacHUD::Get(GetOwningPlayer()) : nullptr;
	bOpensInventory = false;
	if (IsValid(HUD))
	{
		// The inventory opens only over the game, so it waits until the stack has let go of this screen.
		HUD->OpenInventorySoon();
	}
}

void UEvacPauseScreenWidget::BindButtons()
{
	ResumeButton->SetLabel(LOCTEXT("Resume", "Resume"));
	ResumeButton->OnClicked().AddUObject(this, &UEvacPauseScreenWidget::HandleBackAction);

	InventoryButton->SetLabel(UE_EVAC_UI_TEXT("HUD.Inventory"));
	InventoryButton->OnClicked().AddWeakLambda(this, [this]()
	{
		bOpensInventory = true;
		Close();
	});

	CloseButton->SetIsFocusable(false);
	CloseButton->OnClicked().AddUObject(this, &UEvacPauseScreenWidget::HandleBackAction);

	SettingsButton->SetLabel(LOCTEXT("Settings", "Settings"));
	SettingsButton->OnClicked().AddWeakLambda(this, [this]()
	{
		UEvacSettingsScreenWidget::Open(GetRootLayout());
	});

	LeaveButton->SetLabel(LOCTEXT("LeaveGame", "Main menu"));
	LeaveButton->OnClicked().AddWeakLambda(this, [this]()
	{
		if (UEvacSessionSubsystem* Sessions = UEvacSessionSubsystem::Get(this))
		{
			Sessions->LeaveToMainMenu();
		}
	});
}

void UEvacPauseScreenWidget::SetupHints()
{
	AddHint(EEvacHintKey::Accept, UE_EVAC_UI_TEXT("Hint.Select"));
	AddBackHint(UE_EVAC_UI_TEXT("Hint.BackToGame"));
}

UWidget* UEvacPauseScreenWidget::NativeGetDesiredFocusTarget() const
{
	return ResumeButton;
}

#undef LOCTEXT_NAMESPACE
