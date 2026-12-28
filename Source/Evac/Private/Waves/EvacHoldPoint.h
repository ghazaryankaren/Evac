#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/Actor.h"
#include "EvacHoldPoint.generated.h"

class AEvacEnemyCharacter;
class AEvacHelicopter;
class AEvacSignalSmoke;
class AEvacSurvivorCharacter;
class AEvacWaveSpawnPoint;
class UEvacEnemyDefinition;
class UEvacInteractableComponent;
class UEvacInteractionDefinition;
class UEvacSignalSmokeDefinition;
class UEvacWaveSet;
class USphereComponent;

/** Decides when the clock of the hold runs. Kept apart from the hold point so tests can check it without a world. */
struct FEvacHoldRules
{
	/**
	 * Whether the helicopter is so close that it lands whatever happens on the pad. From then on the clock no longer stops and the
	 * hold cannot be lost. ApproachSeconds is 0 on a map without a helicopter.
	 */
	static bool IsLandingCertain(const float SecondsLeft, const float ApproachSeconds);

	/** bHeld: whether a survivor who is not down is on the pad. */
	static bool ShouldClockRun(const bool bHeld, const float SecondsLeft, const float ApproachSeconds);
};

/**
 * The evacuation pad, the final part of the match. A survivor calls the helicopter on its radio and marks the landing spot with a
 * smoke can. Until the helicopter arrives, the waves of the wave set come from the map's spawn points. The helicopter and the waves
 * go by one clock, which runs only while a survivor holds the pad. If everyone falls before the helicopter is in sight, the pad
 * waits for another call. Once the helicopter has landed, it waits until every survivor is inside and flies off, and the match
 * ends. On a map without a helicopter, the match ends once every survivor is standing on the pad. All of this runs on the server
 * and is replicated through the game state.
 */
UCLASS()
class AEvacHoldPoint final : public AActor
{
	GENERATED_BODY()

public:
	AEvacHoldPoint();

	const UEvacWaveSet* GetWaveSet() const
	{
		return WaveSet;
	}

	/** The radio call. Starts the waves and the helicopter's timer. Works again only after a lost hold. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Evac|Waves")
	void StartHold();

	UFUNCTION(BlueprintPure, Category = "Evac|Waves")
	bool HasStarted() const
	{
		return bStarted;
	}

	const UEvacSignalSmokeDefinition* GetSignalSmoke() const
	{
		return SignalSmoke;
	}

	/** Returns the helicopter's landing spot, or the center of the pad on a map without a helicopter. */
	FVector GetSmokeSpot() const;

	/** Server only. Throws the smoke can from From to the landing spot. Without a Thrower, the can just drops at From. */
	void SpawnSignalSmoke(const FVector& From, AEvacSurvivorCharacter* Thrower);

	/** Server only. Drops the smoke can on the landing spot when nobody can throw it. */
	void DropSignalSmoke();

#if WITH_EDITOR
	/** Reports a missing wave set, enemy class or radio interaction, and waves whose direction has no spawn point on the map. */
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** An enemy of a wave that has not been spawned yet. */
	struct FQueuedEnemy
	{
		TWeakObjectPtr<const UEvacEnemyDefinition> Enemy;

		/** Where its middle will be, facing the way it will go. */
		FTransform Spot;

		/** The survivor it goes after. Null: it searches the pad. */
		TWeakObjectPtr<AEvacSurvivorCharacter> Target;

		int32 WaveIndex = INDEX_NONE;
	};

	/** Server only. Makes the HUD announce the direction of a wave. */
	void WarnWave(const int32 Index);

	/**
	 * Server only. Finds places for the enemies of a wave at the spawn points of its direction and queues them, one spawn per frame.
	 * They go after the survivor nearest to the pad.
	 */
	void SpawnWave(const int32 Index);

	TArray<AEvacWaveSpawnPoint*> FindSpawnPoints(const FName Direction) const;

	/** Returns the survivor nearest to the pad who is not down, or null. */
	AEvacSurvivorCharacter* FindNearestSurvivor() const;

	/** Server only. Spawns the first enemy in SpawnQueue and leaves the next one to the next frame, because each takes 2-3 ms. */
	void SpawnNextEnemy();

	void SpawnEnemy(const FQueuedEnemy& Queued);

	/** Server only. Stops the clock and the waves while nobody holds the pad, and lets them go on once somebody does. */
	void CheckPad();

	/** Whether a survivor who is not down is on the pad, ignoring height. */
	bool IsHeld() const;

	/** Server only. Everyone has fallen: the hold is lost unless the landing is certain. */
	void OnSurvivorsReturn();

	/** Server only. Puts the pad back to where it was before the radio call. */
	void LoseHold();

	/** Clears every timer except the one of the evacuation. */
	void ClearHoldTimers();

	/** Server only. Ends the waves. The helicopter is on the pad and waits. */
	void EndHold();

	/** Server only. Starts the end of the match once every survivor is in the helicopter, or on the pad if the map has no helicopter. */
	void CheckEvacuation();

	/** Whether every survivor is in the helicopter. If Helicopter is null, whether every survivor is on the pad and not down. */
	bool IsEveryoneAboard(const AEvacHelicopter* Helicopter) const;

	UFUNCTION()
	void OnRadioUsed(AEvacSurvivorCharacter* Caller);

	/** Server only. Makes the caller throw the smoke can, using an ability granted for this one throw. */
	void ThrowSignalSmoke(AEvacSurvivorCharacter* Caller);

	/** The extent of the pad: where a survivor has to be to hold it. Also the evacuation zone on a map without a helicopter. */
	UPROPERTY(VisibleAnywhere, Category = "Evac|Waves")
	TObjectPtr<USphereComponent> Area;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Waves")
	TObjectPtr<UEvacInteractableComponent> Radio;

	UPROPERTY(EditAnywhere, Category = "Evac|Waves")
	TObjectPtr<const UEvacWaveSet> WaveSet;

	/** Character class of the enemies; the wave provides the enemy type. */
	UPROPERTY(EditAnywhere, Category = "Evac|Waves")
	TSubclassOf<AEvacEnemyCharacter> EnemyClass;

	/** The radio call: hold time, reach and prompt. */
	UPROPERTY(EditAnywhere, Category = "Evac|Waves")
	TObjectPtr<const UEvacInteractionDefinition> RadioInteraction;

	/** Smoke that marks the pad until the helicopter lands. If empty, there is no smoke. */
	UPROPERTY(EditAnywhere, Category = "Evac|Waves")
	TObjectPtr<const UEvacSignalSmokeDefinition> SignalSmoke;

	bool bStarted = false;

	TArray<FQueuedEnemy> SpawnQueue;
	FTimerHandle SpawnQueueTimerHandle;

	/** Repeats CheckEvacuation, then ends the match after the flight. */
	FTimerHandle EvacuationTimerHandle;

	FTimerHandle ThrowTimerHandle;

	/** Repeats CheckPad during the hold. */
	FTimerHandle PadCheckTimerHandle;

	/** Warnings, waves and the end of the hold. They stop and go on together with the clock of the hold. */
	TArray<FTimerHandle> ScheduleTimerHandles;

	/** Every enemy of this hold, living or dead. */
	TArray<TWeakObjectPtr<AEvacEnemyCharacter>> WaveEnemies;

	TWeakObjectPtr<AEvacSignalSmoke> SmokeCan;
};
