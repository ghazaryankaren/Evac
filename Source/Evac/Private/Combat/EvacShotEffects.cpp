#include "Combat/EvacShotEffects.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "NiagaraComponent.h"
#include "NiagaraDataInterfaceArrayFunctionLibrary.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace EvacShotEffects
{
	const FName MuzzlePosition(TEXT("User.MuzzlePosition"));
	const FName ImpactPositions(TEXT("User.ImpactPositions"));
	const FName ImpactNormals(TEXT("User.ImpactNormals"));
	const FName NumberOfHits(TEXT("User.NumberOfHits"));
	const FName Direction(TEXT("User.Direction"));
	const FName Trigger(TEXT("User.Trigger"));

	/**
	 * Spawns a system that stays inactive until its parameters are set. Null without a world or a system. Uses the world's
	 * component pool, because a shotgun shot shows a tracer and an impact for every pellet on every machine.
	 */
	UNiagaraComponent* SpawnInactive(UWorld* World, UNiagaraSystem* System, const FVector& Location, const FRotator& Rotation)
	{
		if (!IsValid(System) || !IsValid(World))
		{
			return nullptr;
		}
		return UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, System, Location, Rotation, FVector::OneVector,
			/*bAutoDestroy=*/true, /*bAutoActivate=*/false, ENCPoolMethod::AutoRelease);
	}
}

namespace UE::Evac::ShotEffects
{
	void ShowFlash(UNiagaraSystem* System, USceneComponent* Gun, const FName Socket, const FVector& Direction)
	{
		if (!IsValid(System) || !IsValid(Gun))
		{
			return;
		}
		if (UNiagaraComponent* Flash = UNiagaraFunctionLibrary::SpawnSystemAttached(System, Gun, Socket, FVector::ZeroVector,
				FRotator::ZeroRotator, EAttachLocation::SnapToTarget, /*bAutoDestroy=*/true, /*bAutoActivate=*/false,
				ENCPoolMethod::AutoRelease))
		{
			Flash->SetVariableVec3(EvacShotEffects::Direction, Direction);
			Flash->SetVariableBool(EvacShotEffects::Trigger, /*InValue=*/true);
			Flash->Activate();
		}
	}

	void ShowSpentCase(UNiagaraSystem* System, USceneComponent* Gun, const FTransform& Port)
	{
		if (!IsValid(System) || !IsValid(Gun))
		{
			return;
		}
		if (UNiagaraComponent* Case = UNiagaraFunctionLibrary::SpawnSystemAttached(System, Gun, NAME_None, Port.GetLocation(),
				Port.Rotator(), EAttachLocation::KeepRelativeOffset, /*bAutoDestroy=*/true, /*bAutoActivate=*/false,
				ENCPoolMethod::AutoRelease))
		{
			Case->SetVariableBool(EvacShotEffects::Trigger, /*InValue=*/true);
			Case->Activate();
		}
	}

	void ShowTracer(UWorld* World, UNiagaraSystem* System, const FVector& Muzzle, const FVector& End)
	{
		const FRotator Rotation = (End - Muzzle).GetSafeNormal().Rotation();
		if (UNiagaraComponent* Trail = EvacShotEffects::SpawnInactive(World, System, Muzzle, Rotation))
		{
			Trail->SetVariablePosition(EvacShotEffects::MuzzlePosition, Muzzle);
			UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayVector(Trail, EvacShotEffects::ImpactPositions, { End });
			Trail->SetVariableBool(EvacShotEffects::Trigger, /*InValue=*/true);
			Trail->Activate();
		}
	}

	void ShowImpact(UWorld* World, UNiagaraSystem* System, const TOptional<FVector>& Muzzle, const FVector& Point, const FVector& Normal)
	{
		if (UNiagaraComponent* Impact = EvacShotEffects::SpawnInactive(World, System, Point, Normal.Rotation()))
		{
			if (Muzzle.IsSet())
			{
				Impact->SetVariablePosition(EvacShotEffects::MuzzlePosition, Muzzle.GetValue());
			}
			UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayPosition(Impact, EvacShotEffects::ImpactPositions, { Point });
			UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayVector(Impact, EvacShotEffects::ImpactNormals, { Normal });
			Impact->SetVariableInt(EvacShotEffects::NumberOfHits, 1);
			Impact->Activate();
		}
	}
}
