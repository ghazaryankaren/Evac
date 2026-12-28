#include "UI/Game/EvacPlaceButtonWidget.h"

#include "Components/Button.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "InputAction.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Game/EvacKeyCapWidget.h"

void UEvacPlaceButtonWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Button->OnClicked.AddUniqueDynamic(this, &UEvacPlaceButtonWidget::OnButtonClicked);
}

void UEvacPlaceButtonWidget::OnButtonClicked()
{
	OnPressed.ExecuteIfBound();
}

void UEvacPlaceButtonWidget::SetAction(const UInputAction* Action)
{
	Key->SetAction(Action);
}

void UEvacPlaceButtonWidget::SetWeapon(const UEvacWeaponDefinition* Weapon, const bool bInHand)
{
	// Hide the whole widget and not just its button, or the row would keep the gap next to it.
	SetVisibility(IsValid(Weapon) ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!IsValid(Weapon))
	{
		return;
	}
	UE::Evac::Widgets::ShowOrCollapse(Mark, bInHand);
	Key->SetLit(bInHand);
	// The icons are full-color pictures, so a weapon that is not in hand is dimmed slightly instead of tinted.
	const FLinearColor IdleColor(1.f, 1.f, 1.f, 0.78f);
	Icon->SetColorAndOpacity(bInHand ? FLinearColor::White : IdleColor);
	// Keeps the size set in the widget blueprint.
	UTexture2D* Picture = Weapon->HUDIcon;
	if (IsValid(Picture) && Icon->GetBrush().GetResourceObject() != Picture)
	{
		Icon->SetBrushResourceObject(Picture);
	}
}
