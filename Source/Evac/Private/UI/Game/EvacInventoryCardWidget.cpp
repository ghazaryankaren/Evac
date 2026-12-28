#include "UI/Game/EvacInventoryCardWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "EvacUIText.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Game/EvacInventoryStyle.h"

namespace EvacInventoryCardWidget
{
	constexpr float EmptyOpacity = 0.45f;
}

void UEvacInventoryCardWidget::SetPlace(const int32 Place, const UEvacWeaponDefinition* Weapon, const int32 Magazine, const FMarks& Marks)
{
	UE::Evac::Widgets::SetText(PlaceText, FText::AsNumber(Place + 1));
	SetLabel(IsValid(Weapon) ? Weapon->DisplayName : UE_EVAC_UI_TEXT("Inventory.Empty"));
	FText Rounds;
	if (IsValid(Weapon) && Weapon->IsFirearm())
	{
		const FText Pattern = UE_EVAC_UI_TEXT("Inventory.Magazine");
		Rounds = UE::Evac::Inventory::FormatRounds(Pattern, FText::GetEmpty(), Magazine, Weapon->MagazineSize);
	}
	UE::Evac::Widgets::SetText(MagazineText, Rounds);
	SetLabelOpacity(IsValid(Weapon) ? 1.f : EvacInventoryCardWidget::EmptyOpacity);
	UTexture2D* Silhouette = IsValid(Weapon) ? Weapon->HUDIcon.Get() : nullptr;
	if (IsValid(Silhouette))
	{
		WeaponIcon->SetBrushResourceObject(Silhouette);
	}
	UE::Evac::Widgets::ShowOrHide(WeaponIcon, IsValid(Silhouette));
	UE::Evac::Widgets::ShowOrHide(HandMark, Marks.bInHand && !Marks.bMoving);
	UE::Evac::Widgets::ShowOrHide(MoveMark, Marks.bMoving);
	UE::Evac::Widgets::ShowOrHide(CurrentMark, Marks.bCurrent);
	if (Marks.bMoving != HasOwnPlate())
	{
		SetOwnPlate(Marks.bMoving ? TOptional<FLinearColor>(MovingColor) : TOptional<FLinearColor>());
		RefreshLook();
	}
}

void UEvacInventoryCardWidget::OnLookChanged(const bool bShowFocus)
{
	Super::OnLookChanged(bShowFocus);
	const FLinearColor Ink = GetInkColor(bShowFocus);
	UWidget* const Parts[] = { PlaceText.Get(), MagazineText.Get(), HandMark.Get(), MoveMark.Get() };
	for (UWidget* Part : Parts)
	{
		if (UTextBlock* Block = Cast<UTextBlock>(Part))
		{
			Block->SetColorAndOpacity(FSlateColor(Ink));
		}
	}
	// The icons are full-color pictures, and a tint would spoil them.
	WeaponIcon->SetColorAndOpacity(FLinearColor::White);
}
