#include "Audio/EvacAudioSettings.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Evac.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace EvacAudio
{
	static TAutoConsoleVariable<int32> CVarLog(TEXT("Evac.Audio.Log"), 0,
		TEXT("1: log every sound the game's code plays in the world (world, sound, volume, distance to the local player's view)."));

	/** Returns the machine's role for the EVAC_AUDIO line. */
	static const TCHAR* DescribeNetMode(const ENetMode Mode)
	{
		switch (Mode)
		{
		case NM_Client:
			return TEXT("client");
		case NM_Standalone:
			return TEXT("standalone");
		default:
			return TEXT("server");
		}
	}
}

USoundAttenuation* UEvacAudioSettings::GetLoudAttenuation()
{
	return GetDefault<UEvacAudioSettings>()->LoudAttenuation.Get();
}

USoundAttenuation* UEvacAudioSettings::GetNearAttenuation()
{
	return GetDefault<UEvacAudioSettings>()->NearAttenuation.Get();
}

USoundBase* UEvacAudioSettings::PickOne(const TArray<TObjectPtr<USoundBase>>& Sounds)
{
	return Sounds.Num() > 0 ? Sounds[FMath::RandRange(0, Sounds.Num() - 1)].Get() : nullptr;
}

void UEvacAudioSettings::PlayAt(const UObject* WorldContext, USoundBase* Sound, const FVector& Location, const float Volume,
	const float Pitch, USoundAttenuation* Attenuation)
{
	if (!IsValid(Sound))
	{
		return;
	}
	UGameplayStatics::PlaySoundAtLocation(WorldContext, Sound, Location, Volume, Pitch, /*StartTime=*/0.f, Attenuation);
	if (EvacAudio::CVarLog.GetValueOnGameThread() == 0)
	{
		return;
	}
	const UWorld* World = IsValid(GEngine) ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!IsValid(World))
	{
		return;
	}
	double Distance = -1.0;
	if (const APlayerController* Player = GEngine->GetFirstLocalPlayerController(World))
	{
		FVector Eye;
		FRotator Look;
		Player->GetPlayerViewPoint(Eye, Look);
		Distance = FVector::Dist(Eye, Location);
	}
	UE_LOG(LogEvac, Display, TEXT("EVAC_AUDIO %s %s vol %.2f dist %.0f att %s at %s"), EvacAudio::DescribeNetMode(World->GetNetMode()),
		*Sound->GetName(), Volume, Distance, *GetNameSafe(Attenuation), *Location.ToCompactString());
}
