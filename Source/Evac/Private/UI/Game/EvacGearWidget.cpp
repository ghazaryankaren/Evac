#include "UI/Game/EvacGearWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Characters/EvacInputDefinition.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "EvacPlayerController.h"
#include "InputAction.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/Common/EvacFieldBinding.h"
#include "UI/Common/EvacInputKeysSubsystem.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Game/EvacGearViewModel.h"
#include "UI/Game/EvacHUD.h"
#include "UI/Game/EvacHUDStandIn.h"
#include "UI/Game/EvacKeyCapWidget.h"
#include "UI/Game/EvacPlaceButtonWidget.h"

namespace EvacGearWidget
{
	/** Shows a box whose buttons take clicks while the box itself does not, or collapses it. */
	void ShowBoxOfButtons(UWidget* Box, const bool bShow)
	{
		if (IsValid(Box))
		{
			Box->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		}
	}

	/**
	 * Triggers an input action of the player's survivor, as its key would. Does nothing while the player is driving.
	 *
	 * @param GetAction Picks the action. A pointer to a field of UEvacInputDefinition will do.
	 */
	void PressAction(APlayerController* Owner, TFunctionRef<const UInputAction*(const UEvacInputDefinition*)> GetAction)
	{
		AEvacPlayerController* Player = Cast<AEvacPlayerController>(Owner);
		const AEvacSurvivorCharacter* Survivor = IsValid(Player) ? Cast<AEvacSurvivorCharacter>(Player->GetPawn()) : nullptr;
		if (IsValid(Survivor))
		{
			Player->PressScreenAction(GetAction(Survivor->GetInputDefinition()));
		}
	}
}

void UEvacGearWidget::SetViewModel(UEvacGearViewModel* InViewModel)
{
	if (ViewModel == InViewModel)
	{
		return;
	}
	Unbind();
	ViewModel = InViewModel;
	using FFields = UEvacGearViewModel::FFieldNotificationClassDescriptor;
	UE::Evac::Fields::Bind<UEvacGearWidget>(ViewModel, this,
		{
			{ FFields::bWeaponVisible, &UEvacGearWidget::RefreshWeapon },
			{ FFields::bAmmoVisible, &UEvacGearWidget::RefreshWeapon },
			{ FFields::WeaponName, &UEvacGearWidget::RefreshWeapon },
			{ FFields::AmmoInMagazine, &UEvacGearWidget::RefreshWeapon },
			{ FFields::AmmoReserve, &UEvacGearWidget::RefreshWeapon },
			{ FFields::Places, &UEvacGearWidget::RefreshHands },
			{ FFields::PlaceInHand, &UEvacGearWidget::RefreshHands },
			{ FFields::bHandsFree, &UEvacGearWidget::RefreshHands },
			{ FFields::bVehicleVisible, &UEvacGearWidget::RefreshBoxes },
			{ FFields::bGrenadeVisible, &UEvacGearWidget::RefreshBoxes },
		});
	Refresh();
}

void UEvacGearWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetUpButtons();
}

void UEvacGearWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(GetOwningPlayer()); IsValid(Keys))
	{
		Keys->OnKeysChanged.AddUObject(this, &UEvacGearWidget::OnKeysChanged);
	}
	Refresh();
}

void UEvacGearWidget::NativeDestruct()
{
	Unbind();
	if (UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(GetOwningPlayer()); IsValid(Keys))
	{
		Keys->OnKeysChanged.RemoveAll(this);
	}
	Super::NativeDestruct();
}

void UEvacGearWidget::Unbind()
{
	if (IsValid(ViewModel))
	{
		ViewModel->RemoveAllFieldValueChangedDelegates(this);
	}
	ViewModel = nullptr;
}

void UEvacGearWidget::OnKeysChanged()
{
	Refresh();
}

TArray<UEvacPlaceButtonWidget*> UEvacGearWidget::GetPlaceButtons() const
{
	return { FirstPlace, SecondPlace, ThirdPlace, FourthPlace };
}

void UEvacGearWidget::SetUpButtons()
{
	// Runs immediately, for every widget in this tree. A click that misses the buttons has to reach the game.
	WidgetTree->ForEachWidget([](UWidget* Widget) -> void
	{
		if (!Widget->IsA<UButton>() && Widget->GetVisibility() == ESlateVisibility::Visible)
		{
			Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	});
	const TArray<UEvacPlaceButtonWidget*> Places = GetPlaceButtons();
	for (int32 Place = 0; Place < Places.Num(); ++Place)
	{
		Places[Place]->OnPressed.BindUObject(this, &UEvacGearWidget::OnPlacePressed, Place);
	}
	ReloadButton->OnClicked.AddUniqueDynamic(this, &UEvacGearWidget::OnReloadClicked);
	InventoryButton->OnClicked.AddUniqueDynamic(this, &UEvacGearWidget::OnInventoryClicked);
	DodgeButton->OnClicked.AddUniqueDynamic(this, &UEvacGearWidget::OnDodgeClicked);
	CrouchButton->OnClicked.AddUniqueDynamic(this, &UEvacGearWidget::OnCrouchClicked);
	GrenadeButton->OnClicked.AddUniqueDynamic(this, &UEvacGearWidget::OnGrenadeClicked);
}

void UEvacGearWidget::Refresh()
{
	if (IsValid(ViewModel))
	{
		RefreshBoxes();
		RefreshWeapon();
		RefreshHands();
	}
}

void UEvacGearWidget::RefreshBoxes()
{
	UE::Evac::Widgets::ShowOrCollapse(VehicleBox, ViewModel->IsVehicleVisible());
	EvacGearWidget::ShowBoxOfButtons(GrenadeBox, ViewModel->IsGrenadeVisible());
}

void UEvacGearWidget::RefreshHands()
{
	RefreshPlaces();
	RefreshRows();
	RefreshActions();
}

void UEvacGearWidget::RefreshWeapon()
{
	using namespace UE::Evac::Widgets;
	ShowOrCollapse(WeaponBox, ViewModel->IsWeaponVisible());
	if (!ViewModel->GetWeaponName().EqualTo(ShownWeapon))
	{
		ShownWeapon = ViewModel->GetWeaponName();
		WeaponEntrance.Restart();
	}
	ShowOrCollapse(AmmoBox, ViewModel->IsWeaponVisible() && ViewModel->IsAmmoVisible());
	ShowOrCollapse(ToolLabel, ViewModel->IsWeaponVisible() && !ViewModel->IsAmmoVisible());
	SetText(WeaponNameText, ViewModel->GetWeaponName());
	AmmoText->SetText(MakeTwoDigits(ViewModel->GetAmmoInMagazine()));
	AmmoText->SetColorAndOpacity(FSlateColor(ViewModel->GetAmmoInMagazine() <= 0 ? DangerColor : TextColor));
	SetText(ReserveText, FText::Format(INVTEXT("/ {0}"), ViewModel->GetAmmoReserve()));
}

void UEvacGearWidget::RefreshPlaces()
{
	const TArray<UEvacPlaceButtonWidget*> Places = GetPlaceButtons();
	for (int32 Place = 0; Place < Places.Num(); ++Place)
	{
		Places[Place]->SetWeapon(ViewModel->GetWeaponAt(Place), Place == ViewModel->GetPlaceInHand());
	}
}

void UEvacGearWidget::RefreshRows()
{
	const UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(GetOwningPlayer());
	const bool bKeyboard = IsValid(Keys) && !Keys->IsUsingGamepad();
	const bool bActions = ViewModel->AreHandsFree();
	const bool bAnyButton = ViewModel->HasAnyWeapon() || bActions;
	const UEvacWeaponDefinition* InHand = ViewModel->GetWeaponAt(ViewModel->GetPlaceInHand());
	UE::Evac::Widgets::ShowOrCollapse(PointerHint, bKeyboard && bAnyButton);
	EvacGearWidget::ShowBoxOfButtons(ReloadBox, IsValid(InHand) && InHand->IsFirearm());
	EvacGearWidget::ShowBoxOfButtons(ActionButtons, bActions);
	EvacGearWidget::ShowBoxOfButtons(Tiles, bAnyButton);
	EvacGearWidget::ShowBoxOfButtons(Actions, bAnyButton);
}

void UEvacGearWidget::RefreshActions()
{
	const AEvacPlayerController* Player = Cast<AEvacPlayerController>(GetOwningPlayer());
	const UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(Player);
	const AEvacSurvivorCharacter* Survivor = IsValid(Player) ? Player->GetSurvivorCharacter() : nullptr;
	if (!IsValid(Keys) || !IsValid(Survivor))
	{
		return;
	}
	const UEvacInputDefinition* Input = Survivor->GetInputDefinition();
	const TPair<UEvacKeyCapWidget*, const UInputAction*> Caps[] = {
		{ ReloadKey, Input->ReloadAction },
		{ InventoryKey, Player->GetInventoryAction() },
		{ DodgeKey, Input->DodgeAction },
		{ CrouchKey, Input->CrouchAction },
		{ GrenadeKey, Input->GrenadeAction }
	};
	for (const TPair<UEvacKeyCapWidget*, const UInputAction*>& Cap : Caps)
	{
		Cap.Key->SetAction(Cap.Value);
	}
	const TArray<UEvacPlaceButtonWidget*> Places = GetPlaceButtons();
	for (int32 Place = 0; Place < Places.Num(); ++Place)
	{
		Places[Place]->SetAction(Input->GetPlaceAction(Place));
	}
	// Empty in a vehicle, see UEvacKeyCapWidget::Refresh.
	const FText PointerName = Keys->GetKeyTextFor(Player->GetPointerModeAction());
	if (!PointerName.IsEmpty())
	{
		UE::Evac::Widgets::SetText(PointerKey, PointerName);
	}
}

void UEvacGearWidget::OnPlacePressed(const int32 Place)
{
	EvacGearWidget::PressAction(GetOwningPlayer(), [Place](const UEvacInputDefinition* Input)
	{
		return Input->GetPlaceAction(Place);
	});
}

void UEvacGearWidget::OnReloadClicked()
{
	EvacGearWidget::PressAction(GetOwningPlayer(), &UEvacInputDefinition::ReloadAction);
}

void UEvacGearWidget::OnInventoryClicked()
{
	if (AEvacHUD* HUD = AEvacHUD::Get(GetOwningPlayer()))
	{
		HUD->ToggleInventory();
	}
}

void UEvacGearWidget::OnDodgeClicked()
{
	EvacGearWidget::PressAction(GetOwningPlayer(), &UEvacInputDefinition::DodgeAction);
}

void UEvacGearWidget::OnCrouchClicked()
{
	EvacGearWidget::PressAction(GetOwningPlayer(), &UEvacInputDefinition::CrouchAction);
}

void UEvacGearWidget::OnGrenadeClicked()
{
	EvacGearWidget::PressAction(GetOwningPlayer(), &UEvacInputDefinition::GrenadeAction);
}

void UEvacGearWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!IsValid(ViewModel))
	{
		return;
	}
	RefreshVehicle();
	RefreshGrenade();
	constexpr float WeaponSeconds = 0.25f;
	const FVector2D FromBelow(0.0, 19.2);
	WeaponEntrance.Advance(WeaponBox, InDeltaTime, WeaponSeconds, FromBelow);
}

void UEvacGearWidget::RefreshVehicle()
{
	if (!ViewModel->IsVehicleVisible())
	{
		return;
	}
	const FEvacHUDStill* Still = AEvacHUD::FindStill(GetOwningPlayer());
	const int32 Speed = FMath::RoundToInt(Still != nullptr ? Still->SpeedKmh : ViewModel->GetSpeedKmh());
	if (Speed != ShownSpeed)
	{
		ShownSpeed = Speed;
		UE::Evac::Widgets::SetText(SpeedText, UE::Evac::Widgets::MakeTwoDigits(Speed));
	}
	// A nearly empty tank still shows one percent.
	const float Fuel = Still != nullptr ? Still->FuelShare : ViewModel->GetFuelShare();
	const int32 Percent = Fuel > 0.f ? FMath::Max(1, FMath::RoundToInt(Fuel * 100.f)) : 0;
	if (Percent == ShownFuelPercent)
	{
		return;
	}
	ShownFuelPercent = Percent;
	if (UMaterialInstanceDynamic* Level = TankBar->GetDynamicMaterial())
	{
		Level->SetScalarParameterValue(TEXT("Percent"), Percent / 100.f);
	}
	if (Percent <= 0)
	{
		TankText->SetText(TankEmptyText);
	}
	else
	{
		TankText->SetText(Percent >= 100 ? TankFullText : FText::Format(INVTEXT("{0}%"), Percent));
	}
	TankText->SetColorAndOpacity(FSlateColor(Percent > 0 ? TextColor : DangerColor));
}

void UEvacGearWidget::RefreshGrenade()
{
	const FEvacHUDStill* Still = AEvacHUD::FindStill(GetOwningPlayer());
	const float Share = Still != nullptr ? Still->GrenadeShare : ViewModel->GetGrenadeShare();
	if (Share == ShownGrenadeShare)
	{
		return;
	}
	ShownGrenadeShare = Share;
	if (UMaterialInstanceDynamic* Clock = GrenadeClock->GetDynamicMaterial())
	{
		Clock->SetScalarParameterValue(TEXT("Percent"), Share);
	}
}
