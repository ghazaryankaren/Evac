#include "Audio/EvacAudioSubsystem.h"

#include "Audio/EvacAudioSettings.h"
#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Loading/EvacPreloadSubsystem.h"
#include "Settings/EvacMapSettings.h"
#include "Settings/EvacUserSettings.h"
#include "Sound/SoundBase.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

UEvacAudioSubsystem* UEvacAudioSubsystem::Get(const UObject* WorldContext)
{
	const UGameInstance* Game = UGameplayStatics::GetGameInstance(WorldContext);
	return UGameInstance::GetSubsystem<UEvacAudioSubsystem>(Game);
}

void UEvacAudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (!GetGameInstance()->IsDedicatedServerInstance() && !IsRunningCommandlet())
	{
		FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UEvacAudioSubsystem::OnMapLoaded);
		if (UEvacUserSettings* Settings = UEvacUserSettings::Get())
		{
			Settings->OnSettingChanged.AddUObject(this, &UEvacAudioSubsystem::OnSettingChanged);
		}
		// In the editor the world exists before this subsystem, and no map load follows.
		ApplyVolume();
	}
}

void UEvacAudioSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get())
	{
		Settings->OnSettingChanged.RemoveAll(this);
	}
	Super::Deinitialize();
}

void UEvacAudioSubsystem::OnSettingChanged()
{
	ApplyVolume();
}

void UEvacAudioSubsystem::OnMapLoaded(UWorld* World)
{
	ApplyVolume();
	if (IsValid(World))
	{
		// The lambda is bound to World and the subsystem outlives its worlds, so capturing both is safe.
		UEvacPreloadSubsystem::CallWhenLoaded(World, FSimpleDelegate::CreateWeakLambda(World, [this, World]()
		{
			UpdateMenuMusic(World);
		}));
	}
}

void UEvacAudioSubsystem::ApplyVolume() const
{
	const UEvacUserSettings* Settings = UEvacUserSettings::Get();
	const UWorld* World = GetWorld();
	if (!IsValid(Settings) || !IsValid(World))
	{
		return;
	}
	if (FAudioDeviceHandle Device = World->GetAudioDevice())
	{
		Device->SetTransientPrimaryVolume(Settings->GetMasterVolume());
	}
}

void UEvacAudioSubsystem::UpdateMenuMusic(UWorld* World)
{
	if (!IsValid(World) || World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	const FString Map = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	const bool bMenu = Map == UEvacMapSettings::GetMainMenuMap() || Map == UEvacMapSettings::GetLobbyMap();
	if (bMenu && !IsValid(MenuMusic))
	{
		// The sound loops, so it plays until FadeOut ends it, and it must not start again on the way to the lobby.
		USoundBase* Music = GetDefault<UEvacAudioSettings>()->MenuMusic.Get();
		MenuMusic = UGameplayStatics::SpawnSound2D(World, Music, 1.f, 1.f, 0.f, nullptr, /*bPersistAcrossLevelTransition=*/true,
			/*bAutoDestroy=*/true);
	}
	else if (!bMenu && IsValid(MenuMusic))
	{
		constexpr float FadeOutSeconds = 2.f;
		MenuMusic->FadeOut(FadeOutSeconds, 0.f);
		MenuMusic = nullptr;
	}
}
