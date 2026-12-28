#pragma once

#include "CoreMinimal.h"

class UDecalComponent;
class UMaterialInterface;
class UWorld;
struct FHitResult;

namespace UE::Evac::SurfaceDecal
{
	/**
	 * Spawns a randomly rotated decal on a surface. On a movable object, such as a door or a vehicle, it moves with it. Returns null
	 * without a world or a material.
	 *
	 * @param Half Half of the width, cm.
	 * @param Depth How far the decal projects into the surface to cover steps and rough ground, cm.
	 */
	UDecalComponent* Spawn(UWorld* World, UMaterialInterface* Material, const FHitResult& Surface, const double Half, const double Depth);
}
