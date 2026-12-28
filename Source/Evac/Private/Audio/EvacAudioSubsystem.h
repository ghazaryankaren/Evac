#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "EvacAudioSubsystem.generated.h"

class UAudioComponent;
class UObject;
class UWorld;

/** Sound that outlives a map: the player's volume, and the music that carries over from the main menu to the lobby. */
UCLASS()
class UEvacAudioSubsystem final : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Null without a game instance. */
	static UEvacAudioSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	void OnSettingChanged();
	void OnMapLoaded(UWorld* World);

	/** Applies the player's volume to all sound. Every world has its own audio device, which starts at full volume. */
	void ApplyVolume() const;

	/** Plays the music in the main menu and the lobby, and fades it out in the game. */
	void UpdateMenuMusic(UWorld* World);

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MenuMusic;
};
