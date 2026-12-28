#include "UI/Game/EvacInventoryScreenWidget.h"

#include "Characters/EvacInputDefinition.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Combat/EvacGrenadeDefinition.h"
#include "CommonInputModeTypes.h"
#include "CommonInputSettings.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "Evac.h"
#include "EvacGameState.h"
#include "EvacPlayerController.h"
#include "EvacUIText.h"
#include "GameFramework/PlayerController.h"
#include "ICommonInputModule.h"
#include "Input/UIActionBindingHandle.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UI/Common/EvacButtonWidget.h"
#include "UI/Common/EvacHintButtonWidget.h"
#include "UI/Common/EvacInputHintsWidget.h"
#include "UI/Common/EvacInputKeysSubsystem.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Game/EvacInventoryCardWidget.h"
#include "UI/Game/EvacInventoryStyle.h"

namespace EvacInventoryScreenWidget
{
	/** The weapon picture's intro: duration, s, distance from the right, scale, opacity, extra turn, degrees. */
	constexpr float ItemSeconds = 0.43f;
	constexpr float ItemFrom = 77.f;
	constexpr float ItemFromScale = 0.87f;
	constexpr float ItemFromOpacity = 0.3f;
	constexpr float ItemFromTurn = 5.f;

	/** In place the picture is turned by this angle, degrees, and floats: how far up and down, and the period, s. */
	constexpr float ItemTurn = -12.f;
	constexpr float FloatReach = 3.5f;
	constexpr float FloatSeconds = 4.f;

	constexpr float ScopeSeconds = 0.64f;

	/** Returns an ammo type's name as the player sees it. */
	FText GetAmmoName(const EEvacAmmoType Type)
	{
		switch (Type)
		{
		case EEvacAmmoType::Rifle: return UE_EVAC_UI_TEXT("Ammo.Rifle");
		case EEvacAmmoType::Pistol: return UE_EVAC_UI_TEXT("Ammo.Pistol");
		case EEvacAmmoType::Shells: return UE_EVAC_UI_TEXT("Ammo.Shells");
		default: return UE_EVAC_UI_TEXT("Ammo.Other");
		}
	}

	/** Returns what is in a place: a long gun, a sidearm or a tool, or "Quick slots" for an empty place. */
	FText GetKindName(const UEvacWeaponDefinition* Weapon)
	{
		if (!IsValid(Weapon))
		{
			return UE_EVAC_UI_TEXT("Inventory.QuickSlots");
		}
		if (!Weapon->IsFirearm())
		{
			return UE_EVAC_UI_TEXT("Inventory.Tool");
		}
		return Weapon->Hold == EEvacWeaponHold::Pistol ? UE_EVAC_UI_TEXT("Inventory.Sidearm") : UE_EVAC_UI_TEXT("Inventory.Primary");
	}

	/** Returns the spare rounds, one line for each ammo type a carried firearm uses: "Rifle rounds: 90 / 180". */
	FText FormatSpare(const FEvacInventory& Inventory)
	{
		TArray<FText> Lines;
		for (int32 Index = 0; Index < FEvacInventory::NumAmmoTypes; ++Index)
		{
			const EEvacAmmoType Type = static_cast<EEvacAmmoType>(Index);
			bool bCarried = false;
			for (const TObjectPtr<const UEvacWeaponDefinition>& Weapon : Inventory.Weapons)
			{
				bCarried |= IsValid(Weapon) && Weapon->IsFirearm() && Weapon->AmmoType == Type;
			}
			if (bCarried)
			{
				const int32 Rounds = FEvacInventoryRules::GetSpare(Inventory, Type);
				const int32 Limit = FEvacInventoryRules::GetSpareLimit(Inventory, Type);
				Lines.Add(UE::Evac::Inventory::FormatRounds(UE_EVAC_UI_TEXT("Inventory.Spare"), GetAmmoName(Type), Rounds, Limit));
			}
		}
		return Lines.IsEmpty() ? UE_EVAC_UI_TEXT("Inventory.NoAmmo") : FText::Join(INVTEXT("\n"), Lines);
	}

	/** Returns the grenade line: ready at 0, otherwise the time left. Empty for a negative value. */
	FText FormatGrenade(const int32 Seconds)
	{
		if (Seconds < 0)
		{
			return FText::GetEmpty();
		}
		if (Seconds == 0)
		{
			return UE_EVAC_UI_TEXT("HUD.GrenadeReady");
		}
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Seconds"), FText::AsNumber(Seconds));
		return FText::Format(UE_EVAC_UI_TEXT("HUD.GrenadeCooldown"), Arguments);
	}

	/** Returns whether two inventories look the same on the panel. */
	bool LooksSame(const FEvacInventory& A, const FEvacInventory& B)
	{
		bool bSame = A.Active == B.Active;
		for (int32 Place = 0; Place < FEvacInventory::NumPlaces; ++Place)
		{
			bSame &= A.Weapons[Place] == B.Weapons[Place] && A.Magazines[Place] == B.Magazines[Place];
		}
		for (int32 Type = 0; Type < FEvacInventory::NumAmmoTypes; ++Type)
		{
			bSame &= A.Spare[Type] == B.Spare[Type];
		}
		return bSame;
	}
}

bool UEvacInventoryScreenWidget::CanShow(const APlayerController* Player)
{
	const AEvacSurvivorCharacter* Survivor = IsValid(Player) ? Cast<AEvacSurvivorCharacter>(Player->GetPawn()) : nullptr;
	const UWorld* World = IsValid(Player) ? Player->GetWorld() : nullptr;
	const AEvacGameState* GameState = IsValid(World) ? World->GetGameState<AEvacGameState>() : nullptr;
	return IsValid(Survivor)
		&& !Survivor->IsDead()
		&& !Survivor->IsGettingUp()
		&& !Survivor->IsInVehicle()
		&& !(IsValid(GameState) && (GameState->IsMatchOver() || GameState->IsDeparting()));
}

void UEvacInventoryScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	for (int32 Place = 0; Place < FEvacInventory::NumPlaces; ++Place)
	{
		if (UEvacInventoryCardWidget* Card = GetCard(Place))
		{
			Card->OnFocusReceived().AddWeakLambda(this, [this, Place]()
			{
				CurrentPlace = Place;
			});
			Card->OnClicked().AddWeakLambda(this, [this, Place]()
			{
				PressPlace(Place);
			});
		}
	}
	HandButton->OnClicked().AddUObject(this, &UEvacInventoryScreenWidget::OnHandClicked);
	DropButton->SetLabel(UE_EVAC_UI_TEXT("Inventory.Drop"));
	DropButton->OnClicked().AddUObject(this, &UEvacInventoryScreenWidget::OnDropClicked);
	SwapButton->OnClicked().AddUObject(this, &UEvacInventoryScreenWidget::OnSwapClicked);
}

void UEvacInventoryScreenWidget::SetupHints()
{
	AddBackHint(UE_EVAC_UI_TEXT("Hint.BackToGame"));
	AddHint(EEvacHintKey::UpDown, UE_EVAC_UI_TEXT("Hint.Select"));
	UEvacHintButtonWidget* SwapHint = GetHints()->AddHint(EEvacHintKey::Other, UE_EVAC_UI_TEXT("Inventory.Swap"),
		EEvacHintUse::Button, INVTEXT("X"));
	if (IsValid(SwapHint))
	{
		SwapHint->OnClicked().AddUObject(this, &UEvacInventoryScreenWidget::OnSwapClicked);
	}
	AcceptHint = AddHint(EEvacHintKey::Accept, UE_EVAC_UI_TEXT("Inventory.Take"));
}

void UEvacInventoryScreenWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	bClosesOnRelease = false;
	MovingPlace = INDEX_NONE;
	if (const UEvacEquipmentComponent* Equipment = GetEquipment(); IsValid(Equipment) && Equipment->IsArmed())
	{
		CurrentPlace = Equipment->GetActivePlace();
	}
	// Release the keys held until now, or a burst would go on under the panel. CommonUI does the same on the next frame, but only
	// in its Menu mode, which this screen does not use.
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->GetWorldTimerManager().SetTimerForNextTick(Player, &APlayerController::FlushPressedKeys);
	}
	Refresh();
}

TOptional<FUIInputConfig> UEvacInventoryScreenWidget::GetDesiredInputConfig() const
{
	// The cursor is free and the camera stands still. The game still gets the keys this screen lets through.
	FUIInputConfig Config(ECommonInputMode::All, EMouseCaptureMode::NoCapture, /*bInHideCursorDuringViewportCapture=*/false);
	Config.bIgnoreLookInput = true;
	return Config;
}

UWidget* UEvacInventoryScreenWidget::NativeGetDesiredFocusTarget() const
{
	UEvacInventoryCardWidget* Card = GetCard(CurrentPlace);
	return IsValid(Card) ? static_cast<UWidget*>(Card) : Super::NativeGetDesiredFocusTarget();
}

void UEvacInventoryScreenWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!IsActivated() || IsClosing())
	{
		return;
	}
	if (!CanShow(GetOwningPlayer()))
	{
		Close();
		return;
	}
	Refresh();
	MoveItem(InDeltaTime);
}

bool UEvacInventoryScreenWidget::IsOwnKey(const FKey& Key) const
{
	const AEvacPlayerController* Player = Cast<AEvacPlayerController>(GetOwningPlayer());
	const UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(Player);
	return IsValid(Keys) && IsValid(Player) && Keys->IsKeyFor(Player->GetInventoryAction(), Key);
}

bool UEvacInventoryScreenWidget::IsWalkingKey(const FKey& Key) const
{
	const UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(GetOwningPlayer());
	const AEvacSurvivorCharacter* Survivor = Cast<AEvacSurvivorCharacter>(GetOwningPlayerPawn());
	return IsValid(Keys)
		&& IsValid(Survivor)
		&& !Key.IsGamepadKey()
		&& Keys->IsKeyFor(Survivor->GetInputDefinition()->MoveAction, Key);
}

bool UEvacInventoryScreenWidget::IsBackKey(const FKey& Key) const
{
	const UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(GetOwningPlayer());
	return IsValid(Keys) && Keys->IsKeyFor(ICommonInputModule::GetSettings().GetEnhancedInputBackAction(), Key);
}

FReply UEvacInventoryScreenWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// Here rather than in NativeOnKeyDown, because a focused button takes Tab as navigation. Repeats belong to the press that
	// opened the panel.
	if (IsOwnKey(InKeyEvent.GetKey()))
	{
		bClosesOnRelease |= !InKeyEvent.IsRepeat();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

FReply UEvacInventoryScreenWidget::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (bClosesOnRelease && IsOwnKey(InKeyEvent.GetKey()))
	{
		bClosesOnRelease = false;
		HandleBackAction();
		return FReply::Handled();
	}
	// The game has to get every other release, because the key may have been down before the panel opened.
	return Super::NativeOnKeyUp(InGeometry, InKeyEvent);
}

FReply UEvacInventoryScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	const bool bSwapKey = Key == EKeys::X || Key == EKeys::Gamepad_FaceButton_Left;
	if (bSwapKey && !InKeyEvent.IsRepeat())
	{
		OnSwapClicked();
		return FReply::Handled();
	}
	// Movement keys go on to the game and back keys to CommonUI. Every other key stops here.
	const FReply Reply = Super::NativeOnKeyDown(InGeometry, InKeyEvent);
	if (Reply.IsEventHandled() || IsWalkingKey(Key) || IsBackKey(Key))
	{
		return Reply;
	}
	return FReply::Handled();
}

FReply UEvacInventoryScreenWidget::NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent)
{
	// The stick moves the focus here. Let through, it would also walk the survivor. The triggers stop here too.
	Super::NativeOnAnalogValueChanged(InGeometry, InAnalogEvent);
	return FReply::Handled();
}

FReply UEvacInventoryScreenWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// A click that misses the buttons must not fire a shot.
	Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	return FReply::Handled();
}

FReply UEvacInventoryScreenWidget::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseButtonDoubleClick(InGeometry, InMouseEvent);
	return FReply::Handled();
}

FReply UEvacInventoryScreenWidget::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseWheel(InGeometry, InMouseEvent);
	return FReply::Handled();
}

UEvacInventoryCardWidget* UEvacInventoryScreenWidget::GetCard(const int32 Place) const
{
	switch (Place)
	{
	case 0: return Card0;
	case 1: return Card1;
	case 2: return Card2;
	case 3: return Card3;
	default: return nullptr;
	}
}

UEvacEquipmentComponent* UEvacInventoryScreenWidget::GetEquipment() const
{
	const AEvacSurvivorCharacter* Survivor = Cast<AEvacSurvivorCharacter>(GetOwningPlayerPawn());
	return IsValid(Survivor) ? Survivor->GetEquipment() : nullptr;
}

const UEvacSurvivorDefinition* UEvacInventoryScreenWidget::GetSurvivorDefinition() const
{
	const AEvacSurvivorCharacter* Survivor = Cast<AEvacSurvivorCharacter>(GetOwningPlayerPawn());
	return IsValid(Survivor) ? Survivor->GetSurvivor() : nullptr;
}

void UEvacInventoryScreenWidget::PressPlace(const int32 Place)
{
	UEvacEquipmentComponent* Equipment = GetEquipment();
	if (!IsValid(Equipment) || IsClosing())
	{
		return;
	}
	CurrentPlace = Place;
	if (MovingPlace == INDEX_NONE)
	{
		OnHandClicked();
		return;
	}
	// The component refuses to swap a place with itself, so the weapon then stays where it is.
	Equipment->RequestSwapPlaces(MovingPlace, Place);
	MovingPlace = INDEX_NONE;
	Refresh();
}

void UEvacInventoryScreenWidget::OnHandClicked()
{
	MovingPlace = INDEX_NONE;
	if (UEvacEquipmentComponent* Equipment = GetEquipment(); IsValid(Equipment) && !IsClosing())
	{
		Equipment->RequestPlace(CurrentPlace);
	}
	Refresh();
}

void UEvacInventoryScreenWidget::OnSwapClicked()
{
	const UEvacEquipmentComponent* Equipment = GetEquipment();
	if (!IsValid(Equipment) || IsClosing())
	{
		return;
	}
	const bool bBeginsToMove = MovingPlace == INDEX_NONE && IsValid(Equipment->GetWeaponAt(CurrentPlace));
	MovingPlace = bBeginsToMove ? CurrentPlace : INDEX_NONE;
	// The next press picks where the weapon goes, so the focus moves from the button to the places.
	FocusLater(GetCard(CurrentPlace));
	Refresh();
}

void UEvacInventoryScreenWidget::OnDropClicked()
{
	MovingPlace = INDEX_NONE;
	if (UEvacEquipmentComponent* Equipment = GetEquipment(); IsValid(Equipment) && !IsClosing())
	{
		Equipment->RequestDropPlace(CurrentPlace);
	}
	Refresh();
}

int32 UEvacInventoryScreenWidget::GetGrenadeSeconds() const
{
	const AEvacSurvivorCharacter* Survivor = Cast<AEvacSurvivorCharacter>(GetOwningPlayerPawn());
	const UEvacSurvivorDefinition* Definition = GetSurvivorDefinition();
	const UEvacGrenadeDefinition* Grenade = IsValid(Definition) ? Definition->Grenade.Get() : nullptr;
	const UWorld* World = GetWorld();
	if (!IsValid(Survivor) || !IsValid(Grenade) || !IsValid(World))
	{
		return INDEX_NONE;
	}
	// The same clock as the HUD's grenade.
	const float Since = static_cast<float>(World->GetTimeSeconds()) - Survivor->GetLastGrenadeTime();
	return FMath::CeilToInt(FMath::Max(0.f, Grenade->Cooldown - Since));
}

void UEvacInventoryScreenWidget::Refresh()
{
	const UEvacEquipmentComponent* Equipment = GetEquipment();
	if (!IsValid(Equipment))
	{
		return;
	}
	const FEvacInventory Now = Equipment->GetInventory();
	const int32 GrenadeSeconds = GetGrenadeSeconds();
	const bool bHandActs = Equipment->CanRequestPlace(CurrentPlace);
	if (MovingPlace != INDEX_NONE && !IsValid(Now.GetWeapon(MovingPlace)))
	{
		// The weapon is gone, for example dropped, so there is nothing to move.
		MovingPlace = INDEX_NONE;
	}
	if (bShownOnce
		&& ShownCurrent == CurrentPlace
		&& ShownMoving == MovingPlace
		&& ShownGrenade == GrenadeSeconds
		&& bShownHandActs == bHandActs
		&& EvacInventoryScreenWidget::LooksSame(Shown, Now))
	{
		return;
	}
	Shown = Now;
	ShownCurrent = CurrentPlace;
	ShownMoving = MovingPlace;
	ShownGrenade = GrenadeSeconds;
	bShownHandActs = bHandActs;
	bShownOnce = true;

	for (int32 Place = 0; Place < FEvacInventory::NumPlaces; ++Place)
	{
		if (UEvacInventoryCardWidget* Card = GetCard(Place))
		{
			UEvacInventoryCardWidget::FMarks Marks;
			Marks.bInHand = Place == Now.Active;
			Marks.bCurrent = Place == CurrentPlace;
			Marks.bMoving = Place == MovingPlace;
			Card->SetPlace(Place, Now.GetWeapon(Place), Now.Magazines[Place], Marks);
		}
	}
	RefreshItem(Now);
	HandButton->SetIsEnabled(bHandActs);
	HandButton->SetLabel(CurrentPlace == Now.Active ? UE_EVAC_UI_TEXT("Inventory.PutAway") : UE_EVAC_UI_TEXT("Inventory.Take"));
	const bool bMoving = MovingPlace != INDEX_NONE;
	UE::Evac::Widgets::SetText(HelpText, bMoving ? UE_EVAC_UI_TEXT("Inventory.HintPlace") : UE_EVAC_UI_TEXT("Inventory.HintPick"));
	UE::Evac::Widgets::SetText(AmmoText, EvacInventoryScreenWidget::FormatSpare(Now));
	UE::Evac::Widgets::SetText(GrenadeText, EvacInventoryScreenWidget::FormatGrenade(GrenadeSeconds));
}

void UEvacInventoryScreenWidget::RefreshItem(const FEvacInventory& Now)
{
	const UEvacWeaponDefinition* Weapon = Now.GetWeapon(CurrentPlace);
	const bool bMoving = MovingPlace != INDEX_NONE;
	const FText Number = UE::Evac::Widgets::MakeTwoDigits(CurrentPlace + 1);
	const UEvacSurvivorDefinition* Definition = GetSurvivorDefinition();
	const FText Owner = IsValid(Definition) ? Definition->DisplayName : FText::GetEmpty();
	UE::Evac::Widgets::SetText(EyebrowText, FText::Format(UE_EVAC_UI_TEXT("Inventory.Owner"), Owner));
	if (ItemShown != Weapon)
	{
		ItemShown = Weapon;
		ItemTime = 0.f;
		if (IsValid(Weapon) && IsValid(Weapon->HUDIcon))
		{
			ItemImage->SetBrushResourceObject(Weapon->HUDIcon);
		}
	}
	UE::Evac::Widgets::ShowOrHide(ItemImage, IsValid(Weapon) && IsValid(Weapon->HUDIcon));
	UE::Evac::Widgets::SetText(SerialText, FText::Format(INVTEXT("EV / {0}"), Number));
	UE::Evac::Widgets::SetText(ItemNameText, IsValid(Weapon) ? Weapon->DisplayName : UE_EVAC_UI_TEXT("Inventory.Empty"));
	UE::Evac::Widgets::SetText(KindText, EvacInventoryScreenWidget::GetKindName(Weapon));
	const bool bFirearm = IsValid(Weapon) && Weapon->IsFirearm();
	UE::Evac::Widgets::ShowOrHide(LoadedBox, bFirearm);
	if (bFirearm)
	{
		UE::Evac::Widgets::SetText(LoadedText, FText::AsNumber(Now.Magazines[CurrentPlace]));
		const int32 Spare = FEvacInventoryRules::GetSpare(Now, Weapon->AmmoType);
		UE::Evac::Widgets::SetText(SpareText, FText::Format(INVTEXT("/ {0}"), Spare));
	}
	const bool bInHand = IsValid(Weapon) && CurrentPlace == Now.Active;
	const FText QuickSlot = FText::Format(UE_EVAC_UI_TEXT("Inventory.QuickSlot"), Number);
	UE::Evac::Widgets::ShowOrCollapse(StateBox, !bMoving);
	UE::Evac::Widgets::SetText(StateText, bInHand ? UE_EVAC_UI_TEXT("Inventory.InHand") : QuickSlot);
	UE::Evac::Widgets::ShowOrCollapse(HelpText, bMoving);
	if (UTexture2D* Picture = bInHand ? InHandIcon : InPlaceIcon; IsValid(Picture))
	{
		StateIcon->SetBrushResourceObject(Picture);
	}
	RefreshButtons(Now);
}

void UEvacInventoryScreenWidget::RefreshButtons(const FEvacInventory& Now)
{
	const bool bWeapon = IsValid(Now.GetWeapon(CurrentPlace));
	const bool bMoving = MovingPlace != INDEX_NONE;
	SwapButton->SetLabel(bMoving ? UE_EVAC_UI_TEXT("Inventory.CancelSwap") : UE_EVAC_UI_TEXT("Inventory.Swap"));
	SwapButton->SetIsEnabled(bWeapon || bMoving);
	for (UEvacButtonWidget* Other : { DropButton.Get(), HandButton.Get() })
	{
		Other->SetVisibility(bMoving ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	}
	DropButton->SetIsEnabled(bWeapon);
	// While a weapon is being moved, the only button cancels the move and takes the space of the others.
	UCanvasPanelSlot* SwapSlot = Cast<UCanvasPanelSlot>(SwapButton->Slot);
	const UCanvasPanelSlot* HandSlot = Cast<UCanvasPanelSlot>(HandButton->Slot);
	if (IsValid(SwapSlot) && IsValid(HandSlot))
	{
		const FVector2D Size = SwapSlot->GetSize();
		SwapWidth = SwapWidth > 0.f ? SwapWidth : static_cast<float>(Size.X);
		const double WholeWidth = HandSlot->GetPosition().X + HandSlot->GetSize().X - SwapSlot->GetPosition().X;
		SwapSlot->SetSize(FVector2D(bMoving ? WholeWidth : SwapWidth, Size.Y));
	}
	if (AcceptHint.IsValid())
	{
		FText Action = UE_EVAC_UI_TEXT("Inventory.Take");
		if (bMoving)
		{
			Action = UE_EVAC_UI_TEXT("Inventory.Move");
		}
		else if (bWeapon && CurrentPlace == Now.Active)
		{
			Action = UE_EVAC_UI_TEXT("Inventory.PutAway");
		}
		AcceptHint->SetHint(EEvacHintKey::Accept, Action);
		UE::Evac::Widgets::ShowOrCollapse(AcceptHint.Get(), bMoving || bShownHandActs);
	}
}

void UEvacInventoryScreenWidget::MoveItem(const float InDeltaTime)
{
	using namespace EvacInventoryScreenWidget;
	const float TimeBefore = ItemTime;
	ItemTime += InDeltaTime;
	const float In = UE::Evac::Widgets::EaseEntrance(ItemTime / ItemSeconds);
	const float Float = -FloatReach * FMath::Cos(ItemTime * 2.f * UE_PI / FloatSeconds);
	ItemImage->SetRenderTranslation(FVector2D(ItemFrom * (1.f - In), Float));
	ItemImage->SetRenderTransformAngle(ItemTurn + ItemFromTurn * (1.f - In));
	ItemImage->SetRenderScale(FVector2D(FMath::Lerp(ItemFromScale, 1.f, In)));
	ItemImage->SetRenderOpacity(FMath::Lerp(ItemFromOpacity, 1.f, In));
	if (TimeBefore >= ScopeSeconds)
	{
		return;
	}
	if (UMaterialInstanceDynamic* Scope = ScopeImage->GetDynamicMaterial())
	{
		Scope->SetScalarParameterValue(TEXT("Entry"), FMath::Clamp(ItemTime / ScopeSeconds, 0.f, 1.f));
	}
}

#if WITH_EDITOR
void UEvacInventoryScreenWidget::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);
	UE::Evac::Widgets::WarnIfNotSet(CompileLog, InHandIcon, GET_MEMBER_NAME_CHECKED(ThisClass, InHandIcon));
	UE::Evac::Widgets::WarnIfNotSet(CompileLog, InPlaceIcon, GET_MEMBER_NAME_CHECKED(ThisClass, InPlaceIcon));
}
#endif
