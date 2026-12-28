#pragma once

#include "CoreMinimal.h"

class UNiagaraSystem;
class USceneComponent;
class UWorld;

/**
 * The particle systems of shots and melee hits all use the same user parameters, so handheld weapons, the vehicle's gun and melee
 * tools spawn them through these functions. A null system shows nothing.
 */
namespace UE::Evac::ShotEffects
{
	/** Attached to Socket of Gun. Direction is a unit vector in world space. */
	void ShowFlash(UNiagaraSystem* System, USceneComponent* Gun, const FName Socket, const FVector& Direction);

	/** Attached to Gun. Port is the ejection port in mesh space. */
	void ShowSpentCase(UNiagaraSystem* System, USceneComponent* Gun, const FTransform& Port);

	void ShowTracer(UWorld* World, UNiagaraSystem* System, const FVector& Muzzle, const FVector& End);

	/** Muzzle is not set for a melee tool. Normal is a unit vector. */
	void ShowImpact(UWorld* World, UNiagaraSystem* System, const TOptional<FVector>& Muzzle, const FVector& Point, const FVector& Normal);
}
