#include "UI/Frontend/EvacQuitScreenWidget.h"

#include "Evac.h"
#include "EvacUIText.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UI/Common/EvacButtonWidget.h"

#define LOCTEXT_NAMESPACE "EvacMenu"

UEvacQuitScreenWidget::UEvacQuitScreenWidget()
{
	SetUpAsDialog();
}

void UEvacQuitScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	CancelButton->SetLabel(UE_EVAC_UI_TEXT("Hint.Cancel"));
	CancelButton->OnClicked().AddUObject(this, &UEvacQuitScreenWidget::HandleBackAction);

	QuitButton->SetLabel(LOCTEXT("Quit", "Quit"));
	QuitButton->OnClicked().AddWeakLambda(this, [this]()
	{
		UE_LOG(LogEvac, Log, TEXT("Menu: the player quits the game"));
		UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, /*bIgnorePlatformRestrictions=*/false);
	});

	CloseButton->SetIsFocusable(false);
	CloseButton->OnClicked().AddUObject(this, &UEvacQuitScreenWidget::HandleBackAction);
}

UWidget* UEvacQuitScreenWidget::NativeGetDesiredFocusTarget() const
{
	return CancelButton;
}

#undef LOCTEXT_NAMESPACE
