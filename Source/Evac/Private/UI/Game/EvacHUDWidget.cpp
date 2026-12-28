#include "UI/Game/EvacHUDWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/PanelWidget.h"
#include "GameFramework/PlayerController.h"
#include "Loading/EvacLoadingScreen.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Settings/EvacUserSettings.h"
#include "UI/Common/EvacFieldBinding.h"
#include "UI/Common/EvacInputKeysSubsystem.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Game/EvacCompassWidget.h"
#include "UI/Game/EvacCrosshairWidget.h"
#include "UI/Game/EvacDoneNoteWidget.h"
#include "UI/Game/EvacDownOverlayWidget.h"
#include "UI/Game/EvacGearWidget.h"
#include "UI/Game/EvacHitArcsWidget.h"
#include "UI/Game/EvacMarkerLayerWidget.h"
#include "UI/Game/EvacObjectiveWidget.h"
#include "UI/Game/EvacVitalsViewModel.h"
#include "UI/Game/EvacVitalsWidget.h"

void UEvacHUDWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetUpClicks();
	MarkerLayer->SetBlocks({ Objective->GetMissionBox(), Compass, Objective->GetTimerBox(), PauseHint, Squad, Gear });
}

void UEvacHUDWidget::SetUpClicks()
{
	// The screen buttons are in Gear. Gear and its parents have to stay hit-testable, or the buttons would not be found. Nothing
	// else is, so a click that misses the buttons still reaches the game.
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	TSet<const UWidget*> ButtonParents;
	for (const UWidget* Widget = Gear; IsValid(Widget); Widget = Widget->GetParent())
	{
		ButtonParents.Add(Widget);
	}
	// Runs immediately, for every widget in the tree. It does not go into the blocks' own trees, so each block leaves hit testing
	// as a whole.
	WidgetTree->ForEachWidget([&ButtonParents](UWidget* Widget) -> void
	{
		if (ButtonParents.Contains(Widget))
		{
			Widget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
		else if (Widget->IsA<UUserWidget>() || Widget->GetVisibility() == ESlateVisibility::Visible)
		{
			Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	});
}

void UEvacHUDWidget::RefreshPauseHint()
{
	const UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(GetOwningPlayer());
	UE::Evac::Widgets::ShowOrCollapse(PauseHint, IsValid(Keys) && !Keys->IsUsingGamepad());
}

void UEvacHUDWidget::OnKeysChanged()
{
	RefreshPauseHint();
}

void UEvacHUDWidget::OnLoadingScreenChanged()
{
	const UEvacLoadingScreen* Loading = UEvacLoadingScreen::Get(this);
	const bool bCovered = IsValid(Loading) && Loading->IsShown();
	SquadEntrance.Hold(bCovered);
	Objective->HoldEntrance(bCovered);
	Gear->HoldEntrance(bCovered);
	OwnVitals->Refill();
	TeammateVitals->Refill();
}

void UEvacHUDWidget::OnSettingChanged()
{
	RefreshScale();
}

void UEvacHUDWidget::RefreshScale()
{
	const UEvacUserSettings* Settings = UEvacUserSettings::Get();
	const float Wanted = IsValid(Settings) ? Settings->GetHUDScale() : 1.f;
	if (Wanted == ShownScale)
	{
		return;
	}
	ShownScale = Wanted;
	// Each block scales from the corner it sits in.
	const TPair<UWidget*, FVector2D> Blocks[] = {
		{ Objective->GetMissionBox(), FVector2D(0.0, 0.0) },
		{ Squad, FVector2D(0.0, 1.0) },
		{ Gear, FVector2D(1.0, 1.0) }
	};
	for (const TPair<UWidget*, FVector2D>& Block : Blocks)
	{
		Block.Key->SetRenderTransformPivot(Block.Value);
		Block.Key->SetRenderScale(FVector2D(Wanted));
	}
}

void UEvacHUDWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacHUDWidget::NativeTick);
	Super::NativeTick(MyGeometry, InDeltaTime);
	constexpr float SquadSeconds = 0.55f;
	const FVector2D FromBelow(0.0, 19.2);
	SquadEntrance.Advance(Squad, InDeltaTime, SquadSeconds, FromBelow);
}

void UEvacHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get(); IsValid(Settings))
	{
		Settings->OnSettingChanged.AddUObject(this, &UEvacHUDWidget::OnSettingChanged);
	}
	if (UEvacLoadingScreen* Loading = UEvacLoadingScreen::Get(this); IsValid(Loading))
	{
		Loading->OnShownChanged.AddUObject(this, &UEvacHUDWidget::OnLoadingScreenChanged);
	}
	if (UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(GetOwningPlayer()); IsValid(Keys))
	{
		Keys->OnKeysChanged.AddUObject(this, &UEvacHUDWidget::OnKeysChanged);
	}
	OnSettingChanged();
	OnLoadingScreenChanged();
	OnKeysChanged();
}

void UEvacHUDWidget::NativeDestruct()
{
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get(); IsValid(Settings))
	{
		Settings->OnSettingChanged.RemoveAll(this);
	}
	if (UEvacLoadingScreen* Loading = UEvacLoadingScreen::Get(this); IsValid(Loading))
	{
		Loading->OnShownChanged.RemoveAll(this);
	}
	if (UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(GetOwningPlayer()); IsValid(Keys))
	{
		Keys->OnKeysChanged.RemoveAll(this);
	}
	SetObjective(nullptr);
	SetMarkers(nullptr);
	SetVitals(/*InOwn=*/nullptr, /*InTeammate=*/nullptr);
	SetGear(/*InGear=*/nullptr);
	Super::NativeDestruct();
}

void UEvacHUDWidget::NoteHit(const FVector& From)
{
	HitArcs->NoteHit(From);
}

void UEvacHUDWidget::SetVitals(UEvacVitalsViewModel* InOwn, UEvacVitalsViewModel* InTeammate)
{
	if (IsValid(TeammateVitalsModel))
	{
		TeammateVitalsModel->RemoveAllFieldValueChangedDelegates(this);
	}
	TeammateVitalsModel = InTeammate;
	OwnVitals->SetViewModel(InOwn, LowHealth);
	TeammateVitals->SetViewModel(InTeammate, LowHealth);
	DownShade->SetViewModel(InOwn, LowHealth);
	Down->SetViewModel(InOwn, LowHealth);
	if (IsValid(TeammateVitalsModel))
	{
		using FFields = UEvacVitalsViewModel::FFieldNotificationClassDescriptor;
		UE::Evac::Fields::Bind<UEvacHUDWidget>(TeammateVitalsModel, this, { { FFields::bPresent, &UEvacHUDWidget::RefreshTeammate } });
		RefreshTeammate();
	}
}

void UEvacHUDWidget::RefreshTeammate()
{
	UE::Evac::Widgets::ShowOrCollapse(TeammateVitals, TeammateVitalsModel->IsPresent());
}

void UEvacHUDWidget::SetGear(UEvacGearViewModel* InGear)
{
	Gear->SetViewModel(InGear);
	Crosshair->SetViewModel(InGear);
}

void UEvacHUDWidget::SetObjective(UEvacObjectiveViewModel* InObjective)
{
	Objective->SetViewModel(InObjective);
	DoneNote->SetViewModel(InObjective);
}

void UEvacHUDWidget::SetMarkers(UEvacMarkersViewModel* InMarkers)
{
	MarkerLayer->SetViewModel(InMarkers);
}
