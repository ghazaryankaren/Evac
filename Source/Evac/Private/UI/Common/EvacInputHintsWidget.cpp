#include "UI/Common/EvacInputHintsWidget.h"

#include "Blueprint/WidgetTree.h"
#include "CommonInputSubsystem.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Evac.h"
#include "Settings/EvacUserSettings.h"

void UEvacInputHintsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	// Bound here rather than on initialization, to pair with NativeDestruct: CommonUI keeps a closed screen and shows it again
	// later, constructed again but not initialized again. The device may have changed in between.
	if (UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		if (!Input->OnInputMethodChangedNative.IsBoundToObject(this))
		{
			Input->OnInputMethodChangedNative.AddUObject(this, &UEvacInputHintsWidget::OnInputTypeChanged);
		}
		OnInputTypeChanged(Input->GetCurrentInputType());
	}
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get(); IsValid(Settings) && !Settings->OnSettingChanged.IsBoundToObject(this))
	{
		Settings->OnSettingChanged.AddUObject(this, &UEvacInputHintsWidget::OnSettingChanged);
	}
}

void UEvacInputHintsWidget::NativeDestruct()
{
	if (UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		Input->OnInputMethodChangedNative.RemoveAll(this);
	}
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get(); IsValid(Settings))
	{
		Settings->OnSettingChanged.RemoveAll(this);
	}
	Super::NativeDestruct();
}

bool UEvacInputHintsWidget::IsGamepad() const
{
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer());
	return IsValid(Input) && Input->GetCurrentInputType() == ECommonInputType::Gamepad;
}

void UEvacInputHintsWidget::ClearHints()
{
	HintsBox->ClearChildren();
}

UEvacHintButtonWidget* UEvacInputHintsWidget::AddHint(const EEvacHintKey Key, const FText& Text, const EEvacHintUse Use,
	const FText& KeyName /*= FText::GetEmpty()*/)
{
	if (!IsValid(HintClass))
	{
		UE_LOG(LogEvac, Warning, TEXT("Menu: %s names no HintClass, the hint \"%s\" is not shown"), *GetName(), *Text.ToString());
		return nullptr;
	}
	UEvacHintButtonWidget* Hint = WidgetTree->ConstructWidget<UEvacHintButtonWidget>(HintClass);
	Hint->SetHint(Key, Text, KeyName);
	Hint->ShowDevice(IsGamepad());
	Hint->SetVisibility(Use == EEvacHintUse::Button ? ESlateVisibility::Visible : ESlateVisibility::HitTestInvisible);
	if (UHorizontalBoxSlot* HintSlot = HintsBox->AddChildToHorizontalBox(Hint))
	{
		HintSlot->SetPadding(FMargin(HintsBox->GetChildrenCount() > 1 ? Gap : 0.f, 0.f, 0.f, 0.f));
		HintSlot->SetVerticalAlignment(VAlign_Center);
	}
	return Hint;
}

void UEvacInputHintsWidget::OnInputTypeChanged(const ECommonInputType InputType)
{
	ShowDevice(InputType == ECommonInputType::Gamepad);
}

void UEvacInputHintsWidget::OnSettingChanged()
{
	ShowDevice(IsGamepad());
}

void UEvacInputHintsWidget::ShowDevice(const bool bGamepad)
{
	for (UWidget* Child : HintsBox->GetAllChildren())
	{
		if (UEvacHintButtonWidget* Hint = Cast<UEvacHintButtonWidget>(Child))
		{
			Hint->ShowDevice(bGamepad);
		}
	}
}
