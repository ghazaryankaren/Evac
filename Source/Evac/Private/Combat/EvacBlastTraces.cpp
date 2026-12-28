#include "Combat/EvacBlastTraces.h"

#include "Combat/EvacBlastPiece.h"
#include "Combat/EvacEffectsSettings.h"
#include "Combat/EvacGrenadeDefinition.h"
#include "Combat/EvacSurfaceDecal.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "PhysicsEngine/BodySetup.h"
#include "UObject/UObjectIterator.h"

namespace EvacBlastTraces
{
	bool HasAnyOf(const FString& MeshName, const TArray<FString>& Parts)
	{
		return Parts.ContainsByPredicate([&MeshName](const FString& Part)
		{
			return MeshName.Contains(Part);
		});
	}

	/** Spawns one soot decal on a surface, see UE::Evac::SurfaceDecal::Spawn. */
	void SpawnSoot(UWorld* World, UMaterialInterface* Scorch, const FHitResult& Surface, const double Half, const double Depth)
	{
		// The soot is not drawn when it is smaller than this share of the screen.
		constexpr float SmallestOnScreen = 0.004f;
		// Each blast leaves up to thirteen decals, so they do not stay for the whole match, s.
		constexpr float Life = 120.f;
		constexpr float Fade = 10.f;
		if (UDecalComponent* Soot = UE::Evac::SurfaceDecal::Spawn(World, Scorch, Surface, Half, Depth))
		{
			Soot->SetFadeScreenSize(SmallestOnScreen);
			// Do not destroy the owner: soot on the world belongs to the world settings.
			Soot->SetFadeOut(Life, Fade, /*DestroyOwnerAfterFade=*/false);
		}
	}

	/** Leaves soot on the ground under the blast and on the sides of objects around it. */
	void LeaveSoot(UWorld* World, const FVector& Center, const UEvacGrenadeDefinition* Data, const AActor* Ignored)
	{
		if (!IsValid(World) || !IsValid(Data))
		{
			return;
		}
		// How far below the blast to look for the ground, cm.
		constexpr float GroundReach = 250.f;
		// Ground mark: half width as a share of the radius, and depth, cm.
		constexpr double GroundShare = 0.42;
		constexpr double GroundDepth = 30.0;
		// Marks on objects around: search distance and the half widths of the nearest and the farthest mark, all as shares of the
		// radius, and depth, cm.
		constexpr float SideReach = 0.6f;
		constexpr double NearestShare = 0.3;
		constexpr double FarthestShare = 0.12;
		constexpr double SideDepth = 25.0;
		// Number of search directions, and their angle above horizontal, degrees.
		constexpr int32 Directions = 12;
		constexpr float LookUp = 6.f;

		// Traced on the visibility channel: visible surfaces get soot, characters do not.
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacScorch), /*bInTraceComplex=*/false, Ignored);
		FHitResult Surface;
		if (World->LineTraceSingleByChannel(Surface, Center, Center - FVector(0.f, 0.f, GroundReach), ECC_Visibility, Params))
		{
			SpawnSoot(World, Data->Scorch, Surface, Data->Radius * GroundShare, GroundDepth);
		}
		// At most one mark per object, larger when closer.
		TSet<const UPrimitiveComponent*> Marked;
		const float Reach = Data->Radius * SideReach;
		for (int32 Turn = 0; Turn < Directions; ++Turn)
		{
			const FVector Way = FRotator(LookUp, 360.f / Directions * Turn, 0.f).Vector();
			if (World->LineTraceSingleByChannel(Surface, Center, Center + Way * Reach, ECC_Visibility, Params)
				&& !Surface.bStartPenetrating
				&& !Marked.Contains(Surface.GetComponent()))
			{
				Marked.Add(Surface.GetComponent());
				const double Share = FMath::Lerp(NearestShare, FarthestShare, static_cast<double>(Surface.Distance / Reach));
				SpawnSoot(World, Data->Scorch, Surface, Data->Radius * Share, SideDepth);
			}
		}
	}

	/** Throws one instance taken out of its batch into the air, only on this machine. */
	void ThrowPiece(UWorld* World, const UInstancedStaticMeshComponent* From, const FTransform& Place, const FVector& Center,
		const float Reach)
	{
		if (!IsValid(World))
		{
			return;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		AEvacBlastPiece* Piece = World->SpawnActor<AEvacBlastPiece>(AEvacBlastPiece::StaticClass(), Place, Params);
		if (IsValid(Piece))
		{
			Piece->Throw(From, Center, Reach);
		}
	}

	/** Removes the painted weeds at the center of the blast and throws the light litter around it. */
	void ClearScenery(UWorld* World, const FVector& Center, const UEvacGrenadeDefinition* Data)
	{
		if (!IsValid(World) || !IsValid(Data))
		{
			return;
		}
		// Shares of the radius: weeds burn within the first, litter flies within the second.
		constexpr float HeartShare = 0.38f;
		constexpr float WaveShare = 0.75f;
		// At most this many pieces fly, because each one is an actor with physics.
		constexpr int32 MostPieces = 24;
		const FSphere Heart(Center, Data->Radius * HeartShare);
		const FSphere Wave(Center, Data->Radius * WaveShare);
		const UEvacEffectsSettings* Settings = GetDefault<UEvacEffectsSettings>();
		int32 Pieces = 0;
		// An overlap query would miss the weeds, because they have no collision.
		for (TObjectIterator<UInstancedStaticMeshComponent> It; It; ++It)
		{
			UInstancedStaticMeshComponent* Batch = *It;
			UStaticMesh* Mesh = Batch->GetWorld() == World ? Batch->GetStaticMesh().Get() : nullptr;
			if (!IsValid(Mesh) || Batch->GetInstanceCount() == 0 || !FMath::SphereAABBIntersection(Wave, Batch->Bounds.GetBox()))
			{
				continue;
			}
			const bool bBurns = HasAnyOf(Mesh->GetName(), Settings->BurningMeshNames);
			const UBodySetup* Shape = Mesh->GetBodySetup();
			const bool bHasShape = IsValid(Shape) && Shape->AggGeom.GetElementCount() > 0;
			const bool bFlies = !bBurns && bHasShape && HasAnyOf(Mesh->GetName(), Settings->FlyingMeshNames);
			if (!bBurns && !bFlies)
			{
				continue;
			}
			const FSphere& Within = bBurns ? Heart : Wave;
			TArray<int32> Taken = Batch->GetInstancesOverlappingSphere(Within.Center, Within.W, /*bSphereInWorldSpace=*/true);
			if (bFlies)
			{
				Taken.SetNum(FMath::Min(Taken.Num(), MostPieces - Pieces));
				for (const int32 Index : Taken)
				{
					FTransform Place;
					if (Batch->GetInstanceTransform(Index, Place, /*bWorldSpace=*/true))
					{
						ThrowPiece(World, Batch, Place, Center, Wave.W);
						++Pieces;
					}
				}
			}
			if (Taken.Num() > 0)
			{
				Batch->RemoveInstances(Taken);
			}
		}
	}
}

void FEvacBlastTraces::Leave(UWorld* World, const FVector& Center, const UEvacGrenadeDefinition* Data, const AActor* Ignored)
{
	if (!IsValid(World) || !IsValid(Data) || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (IsValid(Data->Scorch))
	{
		EvacBlastTraces::LeaveSoot(World, Center, Data, Ignored);
	}
	EvacBlastTraces::ClearScenery(World, Center, Data);
}
