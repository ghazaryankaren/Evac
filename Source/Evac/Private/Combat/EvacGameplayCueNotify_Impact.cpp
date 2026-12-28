#include "Combat/EvacGameplayCueNotify_Impact.h"

#include "Audio/EvacAudioSettings.h"
#include "Combat/EvacShotEffects.h"
#include "Engine/World.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"

FGameplayCueParameters UEvacGameplayCueNotify_Impact::MakeParameters(AActor* Attacker, const FHitResult& Hit)
{
	FGameplayCueParameters Parameters;
	Parameters.Instigator = Attacker;
	Parameters.EffectCauser = Attacker;
	// A sweep that starts inside the target has no impact point, so its location is the best available.
	Parameters.Location = Hit.bStartPenetrating ? Hit.Location : Hit.ImpactPoint;
	Parameters.Normal = Hit.ImpactNormal;
	return Parameters;
}

bool UEvacGameplayCueNotify_Impact::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	UWorld* World = IsValid(MyTarget) ? MyTarget->GetWorld() : nullptr;
	if (!IsValid(World) || World->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	const FVector Location = Parameters.Location;
	const FVector Normal = Parameters.Normal.IsNearlyZero() ? FVector::UpVector : FVector(Parameters.Normal);
	UEvacAudioSettings::PlayAt(World, UEvacAudioSettings::PickOne(Sounds), Location, /*Volume=*/1.f, /*Pitch=*/1.f,
		UEvacAudioSettings::GetNearAttenuation());
	UE::Evac::ShotEffects::ShowImpact(World, Effect, /*Muzzle=*/NullOpt, Location, Normal);
	return true;
}
