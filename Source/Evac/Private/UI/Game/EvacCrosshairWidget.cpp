#include "UI/Game/EvacCrosshairWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacAimComponent.h"
#include "GameFramework/PlayerController.h"
#include "UI/Common/EvacFieldBinding.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Game/EvacGearViewModel.h"
#include "UI/Game/EvacHUD.h"
#include "UI/Game/EvacHUDStandIn.h"
#include "Vehicle/EvacTurretComponent.h"
#include "Vehicle/EvacTurretDefinition.h"

void UEvacCrosshairWidget::SetViewModel(UEvacGearViewModel* InViewModel)
{
	if (ViewModel == InViewModel)
	{
		return;
	}
	Unbind();
	ViewModel = InViewModel;
	using FFields = UEvacGearViewModel::FFieldNotificationClassDescriptor;
	UE::Evac::Fields::Bind<UEvacCrosshairWidget>(ViewModel, this,
		{
			{ FFields::Crosshair, &UEvacCrosshairWidget::Refresh },
		});
	Refresh();
}

void UEvacCrosshairWidget::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

void UEvacCrosshairWidget::Unbind()
{
	if (IsValid(ViewModel))
	{
		ViewModel->RemoveAllFieldValueChangedDelegates(this);
	}
	ViewModel = nullptr;
}

void UEvacCrosshairWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshStrokes();
}

void UEvacCrosshairWidget::Refresh()
{
	if (IsValid(ViewModel))
	{
		UE::Evac::Widgets::ShowOrCollapse(this, ViewModel->GetCrosshair() != EEvacCrosshairSource::None);
		RefreshStrokes();
	}
}

void UEvacCrosshairWidget::RefreshStrokes()
{
	const float Size = GetWantedSize();
	if (Size == ShownSize)
	{
		return;
	}
	ShownSize = Size;
	// The inner ends of the strokes sit on the edge of the cone of fire.
	constexpr float StrokeLength = 10.f;
	const float Offset = Size * 0.5f + StrokeLength * 0.5f;
	const TPair<UWidget*, FVector2D> Strokes[] = {
		{ CrosshairTop, FVector2D(0.f, -Offset) },
		{ CrosshairBottom, FVector2D(0.f, Offset) },
		{ CrosshairLeft, FVector2D(-Offset, 0.f) },
		{ CrosshairRight, FVector2D(Offset, 0.f) }
	};
	for (const TPair<UWidget*, FVector2D>& Stroke : Strokes)
	{
		Stroke.Key->SetRenderTranslation(Stroke.Value);
	}
}

float UEvacCrosshairWidget::GetWantedSize() const
{
	// Crosshair size at full heat, in layout units. It closes as the gun cools.
	constexpr float OverheatedSize = 90.f;
	// The size changes in steps of this, in layout units, so the strokes do not move for nothing.
	constexpr float SizeStep = 1.f;
	if (!IsValid(ViewModel) || ViewModel->GetCrosshair() == EEvacCrosshairSource::None)
	{
		return ShownSize;
	}
	const APlayerController* Player = GetOwningPlayer();
	if (const FEvacHUDStill* Still = AEvacHUD::FindStill(Player))
	{
		return Still->CrosshairSize;
	}
	if (ViewModel->GetCrosshair() == EEvacCrosshairSource::Weapon)
	{
		const AEvacSurvivorCharacter* Survivor = ViewModel->GetSurvivor();
		return IsValid(Survivor) ? FMath::GridSnap(2.f * GetConeRadius(Survivor->GetAim()->GetCrosshairSpread()), SizeStep) : ShownSize;
	}
	const UEvacTurretComponent* Turret = UEvacTurretComponent::FindMannedBy(Player);
	const UEvacTurretDefinition* Definition = IsValid(Turret) ? Turret->GetDefinition() : nullptr;
	if (!IsValid(Definition))
	{
		return ShownSize;
	}
	const float Size = FMath::GridSnap(2.f * GetConeRadius(Definition->Spread), SizeStep);
	if (!UEvacTurretComponent::IsTurretOverheated(Player))
	{
		return Size;
	}
	return FMath::Max(Size, FMath::GridSnap(OverheatedSize * UEvacTurretComponent::GetTurretHeat(Player), SizeStep));
}

float UEvacCrosshairWidget::GetConeRadius(const float HalfAngle) const
{
	// How far ahead of the camera the edge of the cone is projected, cm. Any distance gives the same radius.
	constexpr float Ahead = 1000.f;
	// A wider cone would not fit on the screen, degrees.
	constexpr float WidestAngle = 60.f;
	// Smallest radius the crosshair can show, in layout units.
	constexpr float SmallestRadius = 3.f;
	// Radius while the cone cannot be projected, in layout units.
	constexpr float UsualRadius = 15.f;
	const APlayerController* Player = GetOwningPlayer();
	if (!IsValid(Player))
	{
		return UsualRadius;
	}
	FVector Location;
	FRotator Rotation;
	Player->GetPlayerViewPoint(Location, Rotation);
	const FVector Forward = Rotation.Vector();
	const FVector Up = FRotationMatrix(Rotation).GetUnitAxis(EAxis::Z);
	const FVector Edge = Forward.RotateAngleAxis(FMath::Clamp(HalfAngle, 0.f, WidestAngle), Up);
	FVector2D Middle;
	FVector2D Side;
	if (!Player->ProjectWorldLocationToScreen(Location + Forward * Ahead, Middle)
		|| !Player->ProjectWorldLocationToScreen(Location + Edge * Ahead, Side))
	{
		return UsualRadius;
	}
	// The viewport scale converts pixels to layout units.
	const float Scale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), UE_KINDA_SMALL_NUMBER);
	return FMath::Max(static_cast<float>(FVector2D::Distance(Middle, Side)) / Scale, SmallestRadius);
}
