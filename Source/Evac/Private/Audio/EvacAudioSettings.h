#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "EvacAudioSettings.generated.h"

class UObject;
class USoundAttenuation;
class USoundBase;

/**
 * The game's shared sound settings (Project Settings, Game, Evac Audio). Code that plays a sound in the world passes one of the
 * two attenuations; without one the sound would be equally loud everywhere. The menu sounds are here too, because all the screens
 * share them.
 *
 * No map references these assets, so DefaultGame.ini always cooks their folder, /Game/Evac/Audio.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Evac Audio"))
class UEvacAudioSettings final : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Null when the setting is empty or UEvacPreloadSubsystem has not loaded it yet. */
	static USoundAttenuation* GetLoudAttenuation();

	/** Null when the setting is empty or UEvacPreloadSubsystem has not loaded it yet. */
	static USoundAttenuation* GetNearAttenuation();

	/** Returns one of the sounds at random, null for an empty list. */
	static USoundBase* PickOne(const TArray<TObjectPtr<USoundBase>>& Sounds);

	/**
	 * Plays a sound at a location in the world. With the console variable Evac.Audio.Log set to 1 it also logs an EVAC_AUDIO
	 * line, from which automated tests tell which machine played which sound. Volume and Pitch multiply the sound's own. A null
	 * Sound plays nothing, and a null Attenuation makes it equally loud everywhere.
	 */
	static void PlayAt(const UObject* WorldContext, USoundBase* Sound, const FVector& Location, const float Volume, const float Pitch,
		USoundAttenuation* Attenuation);

	/** For shots, explosions and the helicopter, which are heard across much of the level. */
	UPROPERTY(Config, EditAnywhere, Category = "Attenuation")
	TSoftObjectPtr<USoundAttenuation> LoudAttenuation;

	/** For footsteps, hits, swings, the gas can and the engine start, which are heard nearby. */
	UPROPERTY(Config, EditAnywhere, Category = "Attenuation")
	TSoftObjectPtr<USoundAttenuation> NearAttenuation;

	/** Plays in the main menu and the lobby, and fades out when the game's map loads. */
	UPROPERTY(Config, EditAnywhere, Category = "Menu")
	TSoftObjectPtr<USoundBase> MenuMusic;

	UPROPERTY(Config, EditAnywhere, Category = "Menu")
	TSoftObjectPtr<USoundBase> ButtonHover;

	UPROPERTY(Config, EditAnywhere, Category = "Menu")
	TSoftObjectPtr<USoundBase> ButtonClick;
};
