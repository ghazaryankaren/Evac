#include "Combat/EvacSurfaceDecal.h"

#include "Components/DecalComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

UDecalComponent* UE::Evac::SurfaceDecal::Spawn(UWorld* World, UMaterialInterface* Material, const FHitResult& Surface, const double Half,
	const double Depth)
{
	if (!IsValid(World) || !IsValid(Material))
	{
		return nullptr;
	}
	// The decal projects into the surface.
	FRotator Rotation = (-Surface.ImpactNormal).Rotation();
	Rotation.Roll = FMath::FRandRange(-180.f, 180.f);
	const FVector Extent(Depth, Half, Half);
	UPrimitiveComponent* Body = Surface.GetComponent();
	const bool bMoves = IsValid(Body) && Body->Mobility == EComponentMobility::Movable;
	if (bMoves)
	{
		return UGameplayStatics::SpawnDecalAttached(Material, Extent, Body, NAME_None, Surface.ImpactPoint, Rotation,
			EAttachLocation::KeepWorldPosition);
	}
	return UGameplayStatics::SpawnDecalAtLocation(World, Material, Extent, Surface.ImpactPoint, Rotation);
}
