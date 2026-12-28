#include "UI/Game/EvacInteractionPromptWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Settings/EvacUserSettings.h"
#include "UI/Common/EvacFieldBinding.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Game/EvacInteractionViewModel.h"

void UEvacInteractionPromptWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	HoldCap.Brush = KeyIcon->GetBrush();
	HoldCap.TextColor = KeyCapTextColor;
	PressCap.Brush = PressKeyPlate->GetBrush();
	PressCap.Color = PressKeyPlate->GetColorAndOpacity();
	PressCap.TextColor = PressKeyText->GetColorAndOpacity();
	SetVisibility(ESlateVisibility::Collapsed);
}

void UEvacInteractionPromptWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get(); IsValid(Settings))
	{
		Settings->OnSettingChanged.AddUObject(this, &UEvacInteractionPromptWidget::OnSettingChanged);
	}
	OnSettingChanged();
}

void UEvacInteractionPromptWidget::NativeDestruct()
{
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get(); IsValid(Settings))
	{
		Settings->OnSettingChanged.RemoveAll(this);
	}
	Unbind();
	Super::NativeDestruct();
}

void UEvacInteractionPromptWidget::RefreshDesigned()
{
	using UE::Evac::Widgets::ShowOrCollapse;
	const bool bAction = !ViewModel->GetActionText().IsEmpty();
	ShowOrCollapse(PromptPlate, bAction);
	ShowOrCollapse(FuelBox, bAction && ViewModel->IsFuelVisible());
	RefreshFuel();
	ShowOrCollapse(HoldRing, ViewModel->IsHold());
	ShowOrCollapse(PressBox, !ViewModel->IsHold());
	ShowOrCollapse(HoldBox, ViewModel->IsHold());
	ShowOrCollapse(RefuseBox, !ViewModel->GetRefuseText().IsEmpty());
	UE::Evac::Widgets::SetText(ActionText, ViewModel->GetActionText());
	UE::Evac::Widgets::SetText(RefuseText, ViewModel->GetRefuseText());
	RefreshProgress();
	const bool bLitCap = ViewModel->IsHold() && ViewModel->IsProgressVisible();
	HoldCap.Color = bLitCap ? KeyCapHeldColor : KeyCapColor;
	HoldCap.Draw(KeyIcon, KeyText, ViewModel->GetKey(), ViewModel->GetKeyText());
	PressCap.Draw(PressKeyPlate, PressKeyText, ViewModel->GetKey(), ViewModel->GetKeyText());
}

void UEvacInteractionPromptWidget::RefreshFuel()
{
	if (UMaterialInstanceDynamic* Level = FuelBar->GetDynamicMaterial())
	{
		Level->SetScalarParameterValue(TEXT("Percent"), ViewModel->GetFuelShare());
	}
}

void UEvacInteractionPromptWidget::RefreshPoint()
{
	if (UCanvasPanelSlot* MarkSlot = Cast<UCanvasPanelSlot>(PointMark->Slot))
	{
		const float PixelsPerUnit = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), UE_KINDA_SMALL_NUMBER);
		MarkSlot->SetPosition(ViewModel->GetScreenPosition() / PixelsPerUnit);
	}
}

void UEvacInteractionPromptWidget::RefreshProgress()
{
	const float Progress = ViewModel->IsProgressVisible() ? ViewModel->GetHoldProgress() : 0.f;
	const bool bHeld = ViewModel->IsHold() && ViewModel->IsProgressVisible();
	const FText& Word = ViewModel->IsHold() ? HoldWord : PressWord;
	HoldText->SetText(bHeld ? FText::Format(INVTEXT("{0}%"), FMath::FloorToInt(Progress * 100.f)) : Word);
	if (UMaterialInstanceDynamic* Ring = HoldRing->GetDynamicMaterial())
	{
		Ring->SetScalarParameterValue(TEXT("Percent"), Progress);
	}
}

float UEvacInteractionPromptWidget::GetTopFromBottom() const
{
	// The column with the refusal, the fuel level and the key hangs from the bottom of the screen and grows upward.
	UWidget* Column = PromptPlate->GetParent();
	const UCanvasPanelSlot* Place = IsValid(Column) ? Cast<UCanvasPanelSlot>(Column->Slot) : nullptr;
	if (!IsValid(Place) || !IsValid(ViewModel) || !ViewModel->IsPromptVisible())
	{
		return 0.f;
	}
	// The rows may have changed this frame, and the layout has not measured them yet.
	Column->ForceLayoutPrepass();
	// The large HUD scales the plate around its center, so half of the growth goes up.
	float Swell = 0.f;
	if (PromptPlate->IsVisible())
	{
		Swell = 0.5f * (PromptPlate->GetRenderTransform().Scale.Y - 1.f) * PromptPlate->GetDesiredSize().Y;
	}
	return Column->GetDesiredSize().Y - Place->GetPosition().Y + Swell;
}

void UEvacInteractionPromptWidget::SetViewModel(UEvacInteractionViewModel* InViewModel)
{
	if (ViewModel == InViewModel)
	{
		return;
	}
	Unbind();
	ViewModel = InViewModel;
	using FFields = UEvacInteractionViewModel::FFieldNotificationClassDescriptor;
	UE::Evac::Fields::Bind<UEvacInteractionPromptWidget>(ViewModel, this,
		{
			{ FFields::bPromptVisible, &UEvacInteractionPromptWidget::RefreshAll },
			{ FFields::Key, &UEvacInteractionPromptWidget::RefreshAll },
			{ FFields::KeyText, &UEvacInteractionPromptWidget::RefreshAll },
			{ FFields::ActionText, &UEvacInteractionPromptWidget::RefreshAll },
			{ FFields::RefuseText, &UEvacInteractionPromptWidget::RefreshAll },
			{ FFields::bHold, &UEvacInteractionPromptWidget::RefreshAll },
			{ FFields::bProgressVisible, &UEvacInteractionPromptWidget::RefreshAll },
			{ FFields::bPointVisible, &UEvacInteractionPromptWidget::RefreshAll },
			{ FFields::bFuelVisible, &UEvacInteractionPromptWidget::RefreshAll },
			{ FFields::ScreenPosition, &UEvacInteractionPromptWidget::RefreshPoint },
			{ FFields::HoldProgress, &UEvacInteractionPromptWidget::RefreshProgress },
			{ FFields::FuelShare, &UEvacInteractionPromptWidget::RefreshFuel },
		});
	RefreshAll();
}

void UEvacInteractionPromptWidget::Unbind()
{
	if (IsValid(ViewModel))
	{
		ViewModel->RemoveAllFieldValueChangedDelegates(this);
	}
	ViewModel = nullptr;
}

void UEvacInteractionPromptWidget::OnSettingChanged()
{
	if (const UEvacUserSettings* Settings = UEvacUserSettings::Get())
	{
		PromptPlate->SetRenderScale(FVector2D(Settings->GetHUDScale()));
	}
}

void UEvacInteractionPromptWidget::RefreshAll()
{
	if (!IsValid(ViewModel) || !ViewModel->IsPromptVisible())
	{
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	SetVisibility(ESlateVisibility::HitTestInvisible);
	UE::Evac::Widgets::ShowOrCollapse(PointMark, ViewModel->IsPointVisible());
	RefreshPoint();
	RefreshDesigned();
}
