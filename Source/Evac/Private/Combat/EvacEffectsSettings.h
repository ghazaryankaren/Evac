#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "EvacEffectsSettings.generated.h"

class UFXSystemAsset;

/** Project settings for combat effects (Project Settings, Game, Evac Effects). */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Evac Effects"))
class UEvacEffectsSettings final : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/**
	 * The engine compiles a Niagara system's pipeline states only when its first component starts, so the first shot, blast or
	 * wound would be invisible for a few frames. UEvacPreloadSubsystem loads these systems at game start and requests their
	 * pipeline states right away, and the loading screen waits until they are compiled.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Loading")
	TArray<TSoftObjectPtr<UFXSystemAsset>> FightEffects;

	/** Name parts of the painted meshes that burn away at the center of a blast. The asset packs have no other marking for weeds. */
	UPROPERTY(Config, EditAnywhere, Category = "Blast")
	TArray<FString> BurningMeshNames;

	/** Name parts of the painted meshes that are light enough for a blast to throw. */
	UPROPERTY(Config, EditAnywhere, Category = "Blast")
	TArray<FString> FlyingMeshNames;
};
