#include "UI/Game/EvacKeyCapWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "UI/Common/EvacInputKeysSubsystem.h"
#include "UI/Common/EvacWidgetHelpers.h"

void UEvacKeyCapWidget::SetAction(const UInputAction* InAction)
{
	if (Action != InAction && IsValid(InAction))
	{
		Action = InAction;
		Refresh();
	}
}

void UEvacKeyCapWidget::SetLit(const bool bInLit)
{
	if (bLit != bInLit)
	{
		bLit = bInLit;
		RefreshCap();
	}
}

void UEvacKeyCapWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	CapLook.Brush = KeyPlate->GetBrush();
	CapLook.Color = KeyPlate->GetColorAndOpacity();
	CapLook.TextColor = KeyText->GetColorAndOpacity();
	// The letter in the widget blueprint is only a placeholder.
	KeyText->SetText(FText::GetEmpty());
}

void UEvacKeyCapWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(GetOwningPlayer()); IsValid(Keys))
	{
		Keys->OnKeysChanged.AddUObject(this, &UEvacKeyCapWidget::OnKeysChanged);
	}
	Refresh();
}

void UEvacKeyCapWidget::NativeDestruct()
{
	if (UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(GetOwningPlayer()); IsValid(Keys))
	{
		Keys->OnKeysChanged.RemoveAll(this);
	}
	Super::NativeDestruct();
}

void UEvacKeyCapWidget::OnKeysChanged()
{
	Refresh();
}

void UEvacKeyCapWidget::Refresh()
{
	const UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(GetOwningPlayer());
	const FKey Key = IsValid(Keys) ? Keys->GetKeyFor(Action) : FKey();
	// In a vehicle the on-foot actions have no keys. Keep the last one, so no empty cap shows on the way out.
	if (!Key.IsValid())
	{
		return;
	}
	// The look depends on the key, not on its name: "Gamepad D-pad Left" would not fit a cap.
	float IconAngle = 0.f;
	UTexture2D* Icon = FindIcon(Key, IconAngle);
	bCap = !IsValid(Icon) && !FEvacKeyCapLook::IsFaceButton(Key);
	KeyPlate->SetRenderTransformAngle(IconAngle);
	UE::Evac::Widgets::ShowOrCollapse(KeyText, !IsValid(Icon));
	if (IsValid(Icon))
	{
		FSlateBrush IconBrush;
		IconBrush.SetResourceObject(Icon);
		IconBrush.DrawAs = ESlateBrushDrawType::Image;
		IconBrush.ImageSize = CapLook.Brush.ImageSize;
		KeyPlate->SetBrush(IconBrush);
		KeyPlate->SetColorAndOpacity(IconColor);
	}
	else
	{
		CapLook.Draw(KeyPlate, KeyText, Key, Keys->GetKeyTextFor(Action));
		RefreshCap();
	}
}

void UEvacKeyCapWidget::RefreshCap()
{
	if (bCap)
	{
		KeyPlate->SetColorAndOpacity(bLit ? LitColor : CapLook.Color);
		KeyText->SetColorAndOpacity(bLit ? FSlateColor(FLinearColor::Black) : CapLook.TextColor);
	}
}

UTexture2D* UEvacKeyCapWidget::FindIcon(const FKey& InKey, float& OutAngle) const
{
	const TObjectPtr<UTexture2D>* Icon = KeyIcons.Find(InKey.GetFName());
	OutAngle = 0.f;
	if (Icon == nullptr && (InKey == EKeys::Gamepad_DPad_Up || InKey == EKeys::Gamepad_DPad_Down))
	{
		// D-pad up and down have no icons of their own: each is the left one, turned.
		constexpr float QuarterTurn = 90.f;
		OutAngle = InKey == EKeys::Gamepad_DPad_Up ? QuarterTurn : -QuarterTurn;
		Icon = KeyIcons.Find(EKeys::Gamepad_DPad_Left.GetFName());
	}
	return Icon != nullptr ? Icon->Get() : nullptr;
}
