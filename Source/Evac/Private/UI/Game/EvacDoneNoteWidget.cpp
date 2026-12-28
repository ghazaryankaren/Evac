#include "UI/Game/EvacDoneNoteWidget.h"

#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "UI/Common/EvacFieldBinding.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Game/EvacHUD.h"
#include "UI/Game/EvacObjectiveViewModel.h"

void UEvacDoneNoteWidget::SetViewModel(UEvacObjectiveViewModel* InViewModel)
{
	if (ViewModel == InViewModel)
	{
		return;
	}
	Unbind();
	ViewModel = InViewModel;
	using FFields = UEvacObjectiveViewModel::FFieldNotificationClassDescriptor;
	UE::Evac::Fields::Bind<UEvacDoneNoteWidget>(ViewModel, this,
		{
			{ FFields::DoneText, &UEvacDoneNoteWidget::Refresh },
		});
	Refresh();
}

void UEvacDoneNoteWidget::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

void UEvacDoneNoteWidget::Unbind()
{
	if (IsValid(ViewModel))
	{
		ViewModel->RemoveAllFieldValueChangedDelegates(this);
	}
	ViewModel = nullptr;
}

void UEvacDoneNoteWidget::Refresh()
{
	if (!IsValid(ViewModel))
	{
		return;
	}
	const bool bDone = !ViewModel->GetDoneText().IsEmpty();
	UE::Evac::Widgets::ShowOrCollapse(DoneBox, bDone);
	if (bDone)
	{
		UE::Evac::Widgets::SetText(DoneText, ViewModel->GetDoneText());
	}
}

void UEvacDoneNoteWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const AEvacHUD* HUD = AEvacHUD::Get(GetOwningPlayer());
	const UCanvasPanelSlot* Place = Cast<UCanvasPanelSlot>(Slot);
	if (!DoneBox->IsVisible() || !IsValid(HUD) || !IsValid(Place))
	{
		return;
	}
	const float PromptTop = HUD->GetPromptTop();
	float Up = 0.f;
	if (PromptTop > 0.f)
	{
		constexpr float Gap = 21.f;
		DoneBox->ForceLayoutPrepass();
		const float OwnBottom = -Place->GetPosition().Y - DoneBox->GetDesiredSize().Y * Place->GetAlignment().Y;
		Up = FMath::Max(0.f, PromptTop + Gap - OwnBottom);
	}
	// Move the box and not the widget itself: only what is inside the widget can still move this frame.
	DoneBox->SetRenderTranslation(FVector2D(0.0, -Up));
}
