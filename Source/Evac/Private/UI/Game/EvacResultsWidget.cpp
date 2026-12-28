#include "UI/Game/EvacResultsWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Evac.h"
#include "EvacUIText.h"
#include "Online/EvacSessionSubsystem.h"
#include "UI/Common/EvacButtonWidget.h"
#include "UI/Common/EvacHintButtonWidget.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Game/EvacResultCardWidget.h"

#define LOCTEXT_NAMESPACE "EvacResults"

namespace EvacResultsWidget
{
	/** Intro length, s. Longer than a menu's, or a bright picture would jump out of the black. */
	constexpr float IntroSeconds = 1.8f;
}

UEvacResultsWidget::UEvacResultsWidget()
{
	SetIntro(EvacResultsWidget::IntroSeconds, 0.f);
	// There is nothing to go back to: the button leaves for the main menu.
	bIsBackHandler = false;
}

void UEvacResultsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	MenuButton->SetLabel(LOCTEXT("ToMenu", "Main menu"));
	MenuButton->OnClicked().AddWeakLambda(this, [this]()
	{
		if (UEvacSessionSubsystem* Sessions = UEvacSessionSubsystem::Get(this))
		{
			Sessions->LeaveToMainMenu();
		}
	});
}

void UEvacResultsWidget::SetupHints()
{
	AddHint(EEvacHintKey::Accept, UE_EVAC_UI_TEXT("Hint.Select"));
}

UWidget* UEvacResultsWidget::NativeGetDesiredFocusTarget() const
{
	return MenuButton;
}

void UEvacResultsWidget::SetResults(const FText& Title, const FText& Time, const TArray<FEvacResultsColumn>& Columns)
{
	UE::Evac::Widgets::SetText(TitleText, Title);
	UE::Evac::Widgets::SetText(TimeText, Time);
	ColumnsBox->ClearChildren();
	if (!IsValid(CardClass))
	{
		UE_LOG(LogEvac, Error, TEXT("Results: %s names no CardClass, the results of %d participants are not shown"), *GetName(),
			Columns.Num());
		return;
	}
	for (const FEvacResultsColumn& Result : Columns)
	{
		AddCard(Result);
	}
}

void UEvacResultsWidget::AddCard(const FEvacResultsColumn& Result)
{
	UEvacResultCardWidget* Card = WidgetTree->ConstructWidget<UEvacResultCardWidget>(CardClass);
	Card->SetResult(Result);
	if (UHorizontalBoxSlot* CardSlot = ColumnsBox->AddChildToHorizontalBox(Card))
	{
		CardSlot->SetPadding(FMargin(ColumnsBox->GetChildrenCount() > 1 ? CardGap : 0.f, 0.f, 0.f, 0.f));
		CardSlot->SetVerticalAlignment(VAlign_Top);
	}
}

#undef LOCTEXT_NAMESPACE
