#include "Combat/EvacBounceSound.h"

#include "Audio/EvacAudioSettings.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

void FEvacBounceSound::Play(const AActor* Thing, const TArray<TObjectPtr<USoundBase>>& Sounds, const FVector& Place,
	const FVector& ImpactVelocity, const FTuning& Tuning)
{
	if (!IsValid(Thing) || !IsValid(Thing->GetWorld()))
	{
		return;
	}
	// A bounce slower than this makes no sound, cm/s.
	constexpr float SlowestHeard = 150.f;
	// Neither does one sooner than this after the last, s.
	constexpr float ShortestInterval = 0.15f;
	// Volume of the softest audible bounce.
	constexpr float SoftestVolume = 0.3f;

	const float Now = Thing->GetWorld()->GetTimeSeconds();
	const float Speed = static_cast<float>(ImpactVelocity.Size());
	if (Thing->GetNetMode() == NM_DedicatedServer || Speed < SlowestHeard || Now - LastTime < ShortestInterval)
	{
		return;
	}
	LastTime = Now;
	const float Volume = FMath::GetMappedRangeValueClamped(FVector2D(SlowestHeard, Tuning.LoudestSpeed),
		FVector2D(SoftestVolume, Tuning.LoudestVolume), Speed);
	UEvacAudioSettings::PlayAt(Thing, UEvacAudioSettings::PickOne(Sounds), Place, Volume,
		FMath::FRandRange(Tuning.LowestPitch, Tuning.HighestPitch), UEvacAudioSettings::GetNearAttenuation());
}
