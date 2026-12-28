#include "UI/Game/EvacMarkerLayerWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanelSlot.h"
#include "GameFramework/PlayerController.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Settings/EvacUserSettings.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Game/EvacHUD.h"
#include "UI/Game/EvacHUDStandIn.h"
#include "UI/Game/EvacMarkerPlacement.h"
#include "UI/Game/EvacMarkerWidget.h"

void UEvacMarkerLayerWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	States[static_cast<int32>(EEvacMarker::Barrel)].Widget = ShootMarkerWidget;
	States[static_cast<int32>(EEvacMarker::Objective)].Widget = ObjectiveMarkerWidget;
	States[static_cast<int32>(EEvacMarker::Teammate)].Widget = TeammateMarkerWidget;
	for (const FMarkerState& State : States)
	{
		UE::Evac::Widgets::ShowOrCollapse(State.Widget.Get(), /*bShow=*/false);
	}
}

void UEvacMarkerLayerWidget::SetViewModel(UEvacMarkersViewModel* InViewModel)
{
	ViewModel = InViewModel;
}

void UEvacMarkerLayerWidget::SetBlocks(const TArray<UWidget*>& InBlocks)
{
	Blocks.Reset(InBlocks.Num());
	for (UWidget* Each : InBlocks)
	{
		if (IsValid(Each))
		{
			Blocks.Add(Each);
		}
	}
}

void UEvacMarkerLayerWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacMarkerLayerWidget::NativeTick);
	Super::NativeTick(MyGeometry, InDeltaTime);
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(States); ++Index)
	{
		UpdateMarker(static_cast<EEvacMarker>(Index), MyGeometry, InDeltaTime);
	}
}

void UEvacMarkerLayerWidget::UpdateMarker(const EEvacMarker Marker, const FGeometry& MyGeometry, const float DeltaTime)
{
	constexpr float FadeSeconds = 0.15f;
	// A smaller move is not visible, pixels.
	constexpr double SmallestMove = 0.5;
	FMarkerState& State = States[static_cast<int32>(Marker)];
	UEvacMarkerWidget* Widget = State.Widget.Get();
	if (!IsValid(Widget))
	{
		return;
	}
	const FEvacMarkerOnScreen Before = State.Shown;
	State.Shown = Project(Marker);
	const FEvacMarkerOnScreen& Shown = State.Shown;
	if (!Shown.bVisible)
	{
		if (Before.bVisible)
		{
			UE::Evac::Widgets::ShowOrCollapse(Widget, /*bShow=*/false);
			State.Time = -1.f;
		}
		return;
	}

	const bool bAppears = !Before.bVisible;
	if (bAppears)
	{
		State.Time = 0.f;
		UE::Evac::Widgets::ShowOrCollapse(Widget, /*bShow=*/true);
	}
	if (State.Time < FadeSeconds)
	{
		State.Time += DeltaTime;
		Widget->SetRenderOpacity(FMath::Clamp(State.Time / FadeSeconds, 0.f, 1.f));
	}
	const bool bSaysTheSame = !bAppears
		&& Shown.Meters == Before.Meters
		&& Shown.Icon == Before.Icon
		&& Shown.Name.EqualTo(Before.Name);
	if (!bSaysTheSame)
	{
		Widget->SetMarker(Shown.Name, Shown.Meters, Shown.Icon);
		// This frame's sizes were measured before the new text was set.
		Widget->ForceLayoutPrepass();
	}

	const double PixelsPerUnit = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), UE_KINDA_SMALL_NUMBER);
	FVector2D Place = Shown.Position / PixelsPerUnit;
	// A target behind the camera has its own place at the bottom edge, between the blocks. The barrel's marker shows what to
	// shoot, so it stays on the barrel even over a block.
	if (!Shown.bBehind && Marker != EEvacMarker::Barrel)
	{
		Place = GetClearPlace(Widget, Place, MyGeometry);
	}
	UCanvasPanelSlot* MarkerSlot = Cast<UCanvasPanelSlot>(Widget->Slot);
	if (IsValid(MarkerSlot) && (bAppears || !Place.Equals(State.Place, SmallestMove / PixelsPerUnit)))
	{
		MarkerSlot->SetPosition(Place);
		State.Place = Place;
	}
}

FEvacMarkerOnScreen UEvacMarkerLayerWidget::Project(const EEvacMarker Marker) const
{
	if (const FEvacHUDStill* Still = AEvacHUD::FindStill(GetOwningPlayer()))
	{
		return Still->Markers[static_cast<int32>(Marker)];
	}
	FEvacMarkerOnScreen Shown;
	if (!IsValid(ViewModel))
	{
		return Shown;
	}
	FVector Place;
	double Distance = 0.0;
	if (!ViewModel->TryGetPlace(Marker, Place, Distance) || !TryGetScreenPosition(Marker, Place, Shown.Position, Shown.bBehind))
	{
		return FEvacMarkerOnScreen();
	}
	Shown.bVisible = true;
	Shown.Name = ViewModel->Get(Marker).Name;
	Shown.Icon = ViewModel->Get(Marker).Icon;
	Shown.Meters = FEvacMarkerPlacement::ToMeters(Distance);
	return Shown;
}

bool UEvacMarkerLayerWidget::TryGetScreenPosition(const EEvacMarker InMarker, const FVector& InPlace, FVector2D& OutPosition,
	bool& bOutBehind) const
{
	const APlayerController* Player = GetOwningPlayer();
	if (!IsValid(Player))
	{
		return false;
	}
	FVector ViewLocation;
	FRotator ViewRotation;
	Player->GetPlayerViewPoint(ViewLocation, ViewRotation);
	int32 ViewportWidth = 0;
	int32 ViewportHeight = 0;
	Player->GetViewportSize(ViewportWidth, ViewportHeight);
	bOutBehind = FVector::DotProduct(InPlace - ViewLocation, ViewRotation.Vector()) <= 0.f;
	const bool bProjected = !bOutBehind
		&& Player->ProjectWorldLocationToScreen(InPlace, OutPosition, /*bPlayerViewportRelative=*/true);
	if (InMarker == EEvacMarker::Barrel)
	{
		return bProjected
			&& OutPosition.X >= 0.f
			&& OutPosition.Y >= 0.f
			&& OutPosition.X <= ViewportWidth
			&& OutPosition.Y <= ViewportHeight;
	}

	const float Scale = UWidgetLayoutLibrary::GetViewportScale(this);
	const float SideMargin = FEvacMarkerPlacement::SideMargin * Scale;
	const float TopMargin = FEvacMarkerPlacement::TopMargin * Scale;
	if (bProjected)
	{
		OutPosition.X = FMath::Clamp(OutPosition.X, SideMargin, FMath::Max(SideMargin, ViewportWidth - SideMargin));
		OutPosition.Y = FMath::Clamp(OutPosition.Y, TopMargin, FMath::Max(TopMargin, ViewportHeight - SideMargin));
		return true;
	}
	// At the bottom edge, on the side the target is on.
	const FVector Right = FRotationMatrix(ViewRotation).GetScaledAxis(EAxis::Y);
	const float Side = FVector::DotProduct((InPlace - ViewLocation).GetSafeNormal2D(), Right);
	const UEvacUserSettings* Settings = UEvacUserSettings::Get();
	const float HUDScale = IsValid(Settings) ? Settings->GetHUDScale() : 1.f;
	OutPosition.X = FEvacMarkerPlacement::GetBehindMarkerX(ViewportWidth, Side, Scale, HUDScale);
	OutPosition.Y = ViewportHeight - FEvacMarkerPlacement::BottomGap * Scale;
	return true;
}

FVector2D UEvacMarkerLayerWidget::GetClearPlace(const UEvacMarkerWidget* Widget, const FVector2D& Place, const FGeometry& MyGeometry) const
{
	const double ScreenHeight = MyGeometry.GetLocalSize().Y;
	if (!IsValid(Widget) || ScreenHeight <= 0.0)
	{
		return Place;
	}
	TArray<FBox2D, TInlineAllocator<8>> Shown;
	for (const TWeakObjectPtr<UWidget>& Entry : Blocks)
	{
		const UWidget* Block = Entry.Get();
		if (IsValid(Block) && Block->IsVisible())
		{
			// Use the painted bounds to account for the large HUD setting: it scales the blocks only when they are drawn.
			const FSlateRect Painted = Block->GetCachedGeometry().GetRenderBoundingRect();
			Shown.Emplace(FVector2D(MyGeometry.AbsoluteToLocal(Painted.GetTopLeft())),
				FVector2D(MyGeometry.AbsoluteToLocal(Painted.GetBottomRight())));
		}
	}
	return FEvacMarkerPlacement::KeepClear(Place, FVector2D(Widget->GetDesiredSize()), Shown, ScreenHeight);
}
