#include "UI/Game/EvacLeanHintWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Characters/EvacInputDefinition.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "EvacUIText.h"
#include "GameFramework/PlayerController.h"
#include "UI/Common/EvacInputKeysSubsystem.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Game/EvacHUD.h"

namespace EvacLeanHintWidget
{
	/** Between the key cap and the word, and on both sides of the key's name. */
	constexpr float Gap = 8.f;
}

float FEvacSoftHint::Advance(const EWish Wish, const float DeltaTime)
{
	switch (Wish)
	{
	case EWish::Show:
		SinceWanted = 0.f;
		break;
	case EWish::Stay:
		SinceWanted += DeltaTime;
		break;
	default:
		SinceWanted = StayTime;
		break;
	}
	const bool bShow = Wish == EWish::Show || SinceWanted < StayTime;
	Opacity = FMath::Clamp(Opacity + (bShow ? DeltaTime / FadeInTime : -DeltaTime / FadeOutTime), 0.f, 1.f);
	return Opacity;
}

void UEvacLeanHintWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;
	Hints = { MakeHint(Root, -1), MakeHint(Root, 1) };
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

UEvacLeanHintWidget::FHint UEvacLeanHintWidget::MakeHint(UCanvasPanel* Root, const int32 Side)
{
	constexpr float WordSize = 12.75f;
	const FVector2D FromCrosshair(150.0, 120.0);
	const bool bRight = Side > 0;

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	UTextBlock* Name = nullptr;
	UOverlay* Key = MakeKey(Name);
	UTextBlock* Word = WidgetTree->ConstructWidget<UTextBlock>();
	Word->SetFont(UE::Evac::Widgets::MakeFont(Font, WordSize, TEXT("Regular")));
	Word->SetColorAndOpacity(FSlateColor(TextColor));
	Word->SetShadowOffset(FVector2D(0.f, 1.f));
	Word->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	Word->SetText(UE_EVAC_UI_TEXT("HUD.Lean"));

	// The key is on the outer side: "Q Lean" to the left of the crosshair, "Lean E" to its right.
	UWidget* const Inner = Word;
	UWidget* const Outer = Key;
	UWidget* const Order[] = { bRight ? Inner : Outer, bRight ? Outer : Inner };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Order); ++Index)
	{
		if (UHorizontalBoxSlot* PartSlot = Row->AddChildToHorizontalBox(Order[Index]))
		{
			PartSlot->SetVerticalAlignment(VAlign_Center);
			PartSlot->SetPadding(FMargin(Index == 0 ? 0.f : EvacLeanHintWidget::Gap, 0.f, 0.f, 0.f));
		}
	}
	if (UCanvasPanelSlot* RowSlot = IsValid(Root) ? Root->AddChildToCanvas(Row) : nullptr)
	{
		RowSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		RowSlot->SetAlignment(FVector2D(bRight ? 0.f : 1.f, 0.5f));
		RowSlot->SetPosition(FVector2D(bRight ? FromCrosshair.X : -FromCrosshair.X, FromCrosshair.Y));
		RowSlot->SetAutoSize(true);
	}
	Row->SetVisibility(ESlateVisibility::Collapsed);

	FHint Hint;
	Hint.Side = Side;
	Hint.Row = Row;
	Hint.Key = Name;
	return Hint;
}

UOverlay* UEvacLeanHintWidget::MakeKey(UTextBlock*& OutName)
{
	constexpr float NameSize = 12.f;
	constexpr float CapSize = 28.f;
	// Fraction of the key cap's texture at each side that does not stretch.
	constexpr float CapMargin = 0.25f;
	FSlateBrush CapBrush;
	CapBrush.SetResourceObject(KeyCap);
	CapBrush.DrawAs = IsValid(KeyCap) ? ESlateBrushDrawType::Box : ESlateBrushDrawType::RoundedBox;
	CapBrush.Margin = FMargin(CapMargin);
	CapBrush.ImageSize = FVector2D(CapSize);
	UImage* Cap = WidgetTree->ConstructWidget<UImage>();
	Cap->SetBrush(CapBrush);
	Cap->SetColorAndOpacity(KeyCapTint);
	OutName = WidgetTree->ConstructWidget<UTextBlock>();
	OutName->SetFont(UE::Evac::Widgets::MakeFont(Font, NameSize, TEXT("Black")));
	OutName->SetColorAndOpacity(FSlateColor(KeyTextColor));
	UOverlay* Key = WidgetTree->ConstructWidget<UOverlay>();
	Key->AddChildToOverlay(Cap);
	if (UOverlaySlot* NameSlot = Key->AddChildToOverlay(OutName))
	{
		NameSlot->SetPadding(FMargin(EvacLeanHintWidget::Gap, 0.f));
		NameSlot->SetHorizontalAlignment(HAlign_Center);
		NameSlot->SetVerticalAlignment(VAlign_Center);
	}
	return Key;
}

void UEvacLeanHintWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Max opacity of the hint while the survivor is not leaning to that side.
	constexpr float IdleOpacity = 0.75f;
	const AEvacHUD* HUD = AEvacHUD::Get(GetOwningPlayer());
	const UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(GetOwningPlayer());
	const AEvacSurvivorCharacter* Survivor = Cast<AEvacSurvivorCharacter>(GetOwningPlayerPawn());
	const bool bCanLean = IsValid(Keys)
		&& IsValid(HUD)
		&& IsValid(Survivor)
		&& !HUD->IsMenuOpen()
		&& !Keys->IsUsingGamepad()
		&& !Survivor->IsDead()
		&& !Survivor->IsInVehicle()
		&& Survivor->GetEquipment()->IsArmedWith(EEvacWeaponSlot::Firearm)
		&& Survivor->IsAimingDownSights();
	for (FHint& Hint : Hints)
	{
		// Show the key of a side when leaning there would look past cover, and while the survivor leans there.
		const bool bLeans = bCanLean && Survivor->GetLean() == Hint.Side;
		FEvacSoftHint::EWish Wish = FEvacSoftHint::EWish::Leave;
		if (bCanLean)
		{
			const bool bUseful = bLeans || Survivor->IsPeekUseful(Hint.Side);
			Wish = bUseful ? FEvacSoftHint::EWish::Show : FEvacSoftHint::EWish::Stay;
		}
		const float Opacity = Hint.Fade.Advance(Wish, InDeltaTime);
		UWidget* Row = Hint.Row.Get();
		UE::Evac::Widgets::ShowOrCollapse(Row, Opacity > 0.f);
		if (Opacity <= 0.f || !IsValid(Row))
		{
			continue;
		}
		Row->SetRenderOpacity(Opacity * (bLeans ? 1.f : IdleOpacity));
		// A hint that is fading out keeps its letter.
		if (bCanLean)
		{
			const UEvacInputDefinition* Actions = Survivor->GetInputDefinition();
			const UInputAction* Action = Hint.Side < 0 ? Actions->LeanLeftAction : Actions->LeanRightAction;
			UE::Evac::Widgets::SetTextIfChanged(Hint.Key.Get(), Keys->GetKeyTextFor(Action));
		}
	}
}
