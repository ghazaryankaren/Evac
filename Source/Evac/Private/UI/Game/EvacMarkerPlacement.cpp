#include "UI/Game/EvacMarkerPlacement.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Vehicle/EvacFuelTankComponent.h"
#include "Vehicle/EvacGasCan.h"
#include "Vehicle/EvacVehicle.h"

FVector2D FEvacMarkerPlacement::KeepClear(const FVector2D& Place, const FVector2D& Size, const TConstArrayView<FBox2D> Blocks,
	const double ScreenHeight)
{
	// Gap between the marker and a block, and how far beside a block the marker starts to move.
	constexpr double Gap = 8.0;
	constexpr double BlendWidth = 90.0;
	const double Left = Place.X - Size.X * 0.5;
	const double Right = Place.X + Size.X * 0.5;
	double Lowered = Place.Y;
	double Raised = Place.Y;
	for (const FBox2D& Block : Blocks)
	{
		if (!Block.bIsValid)
		{
			continue;
		}
		const double Beside = FMath::Max(Block.Min.X - Right, Left - Block.Max.X);
		const double Share = 1.0 - FMath::SmoothStep(0.0, BlendWidth, Beside);
		if (Block.GetCenter().Y < ScreenHeight * 0.5)
		{
			const double Clear = Block.Max.Y + Gap + Size.Y;
			Lowered = FMath::Max(Lowered, FMath::Lerp(Place.Y, Clear, Share));
		}
		else
		{
			const double Clear = Block.Min.Y - Gap;
			Raised = FMath::Min(Raised, FMath::Lerp(Place.Y, Clear, Share));
		}
	}
	// The blocks at the top and at the bottom are far apart, so at most one of the two has moved.
	return FVector2D(Place.X, Lowered > Place.Y ? Lowered : Raised);
}

float FEvacMarkerPlacement::GetBehindMarkerX(const int32 ViewportWidth, const float Side, const float Scale, const float HUDScale)
{
	// The blocks at the bottom of the HUD, in layout units. Both are this far from the edge of the screen and grow away from it.
	constexpr float Edge = 74.f;
	constexpr float HealthWidth = 353.f;
	constexpr float WeaponsWidth = 590.f;
	// The marker's half width plus a gap, next to each block.
	constexpr float HealthGap = 53.f;
	constexpr float WeaponsGap = 56.f;
	constexpr float SmallestScale = 0.01f;
	const float SafeScale = FMath::Max(Scale, SmallestScale);
	const float Units = ViewportWidth / SafeScale;
	const float Middle = Units * 0.5f;
	const float Left = FMath::Min(Edge + HealthWidth * HUDScale + HealthGap, Middle);
	const float Right = FMath::Max(Units - Edge - WeaponsWidth * HUDScale - WeaponsGap, Middle);
	return FMath::Clamp(Middle * (1.f + Side), Left, Right) * SafeScale;
}

int32 FEvacMarkerPlacement::ToMeters(const double Distance)
{
	constexpr double CentimetersInMeter = 100.0;
	return FMath::RoundToInt32(Distance / CentimetersInMeter);
}

const UEvacInteractableComponent* FEvacMarkerPlacement::FindFuelCap(const AActor* Target, const AEvacSurvivorCharacter* Survivor,
	const TInlineComponentArray<UEvacInteractableComponent*>& Spots)
{
	const AEvacVehicle* Car = Cast<AEvacVehicle>(Target);
	if (!IsValid(Car) || !IsValid(Survivor) || !IsValid(Survivor->GetCarriedGasCan()))
	{
		return nullptr;
	}
	const UEvacInteractableComponent* const* Found = Spots.FindByPredicate([Car](const UEvacInteractableComponent* Each)
	{
		return Car->GetFuelTank()->IsCap(Each);
	});
	const bool bUsable = Found != nullptr && (*Found)->IsAvailableTo(Survivor);
	return bUsable ? *Found : nullptr;
}

float FEvacMarkerPlacement::GetDistanceToReach(const AActor* Target, const FVector& From, const FBox& Bounds,
	const UEvacInteractableComponent* Cap, const TInlineComponentArray<UEvacInteractableComponent*>& Spots)
{
	float Nearest = TNumericLimits<float>::Max();
	if (!IsValid(Target))
	{
		return Nearest;
	}
	if (Spots.IsEmpty())
	{
		return FVector::Dist2D(From, Bounds.IsValid ? Bounds.GetClosestPointTo(From) : Target->GetActorLocation());
	}
	for (const UEvacInteractableComponent* Each : Spots)
	{
		if (!IsValid(Cap) || Each == Cap)
		{
			Nearest = FMath::Min(Nearest, static_cast<float>(FVector::Dist2D(From, Each->GetComponentLocation())));
		}
	}
	return Nearest;
}

FVector FEvacMarkerPlacement::GetPlaceOver(const AActor* Target, const FBox& Bounds, const UEvacInteractableComponent* Cap)
{
	// Height of the marker above each kind of spot, cm.
	constexpr float OverCap = 22.f;
	constexpr float OverSpot = 60.f;
	constexpr float OverTop = 40.f;
	constexpr float OverActor = 100.f;
	// Above an object taller than this, measured from its center, the marker would leave the screen, cm.
	constexpr float HighestTop = 300.f;
	if (!IsValid(Target))
	{
		return FVector::ZeroVector;
	}
	if (IsValid(Cap))
	{
		return Cap->GetComponentLocation() + FVector(0.f, 0.f, OverCap);
	}
	// An object without collision always goes by its spot: its bounds are empty, with the center at the world origin.
	const UEvacInteractableComponent* Spot = Target->FindComponentByClass<UEvacInteractableComponent>();
	if (IsValid(Spot) && (Spot->IsMarkedAtSpot() || !Bounds.IsValid))
	{
		return Spot->GetComponentLocation() + FVector(0.f, 0.f, OverSpot);
	}
	if (Bounds.IsValid)
	{
		const FVector Middle = Bounds.GetCenter();
		return FVector(Middle.X, Middle.Y, Middle.Z + FMath::Min(Bounds.GetExtent().Z, HighestTop) + OverTop);
	}
	return Target->GetActorLocation() + FVector(0.f, 0.f, OverActor);
}
