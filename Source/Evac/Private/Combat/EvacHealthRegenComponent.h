#pragma once

#include "CoreMinimal.h"
#include "ActiveGameplayEffectHandle.h"
#include "Components/ActorComponent.h"
#include "EvacHealthRegenComponent.generated.h"

class AEvacSurvivorCharacter;

/** Restores a survivor's health every second and holds that back for a while after a hit. The survivor's data has the numbers. */
UCLASS(ClassGroup = (Evac))
class UEvacHealthRegenComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Server only. Starts the effect that restores health every second. Needs the ability system to be ready. */
	void Start();

	/** Server only. Call it when the character becomes another survivor. */
	void RestartIfRunning();

	/** Server only. A hit has just landed. */
	void Pause();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Never null: only a survivor has this component. */
	AEvacSurvivorCharacter* GetOwningSurvivor() const;

	/** Server only. The active health regeneration effect. */
	FActiveGameplayEffectHandle RegenHandle;

	/** Server only. Resumes the regeneration after a hit. */
	FTimerHandle RecentlyHurtTimerHandle;
};
