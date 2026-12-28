#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "EvacAIController.generated.h"

class AActor;
class AEvacCharacter;
class APawn;
class UAISenseConfig_Hearing;
class UAISenseConfig_Sight;
class UEvacAIDefinition;
class UStateTreeAIComponent;
struct FGameplayEffectSpec;
struct FGameplayTag;
enum class EEvacAbilityInputID : uint8;
enum class EEvacMatchPhase : uint8;

/**
 * Common base of the enemy and bot controllers. Exists on the server only. It stores what the character knows; the decisions are
 * made by the tree set in the character's data, which reads that knowledge.
 */
UCLASS(Abstract)
class AEvacAIController : public AAIController
{
	GENERATED_BODY()

public:
	explicit AEvacAIController(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void Tick(const float DeltaSeconds) override;
	virtual void ActorsPerceptionUpdated(const TArray<AActor*>& UpdatedActors) override;

	/** Not cached: an enemy's data can change its team after possession. */
	virtual FGenericTeamId GetGenericTeamId() const override;

#if ENABLE_VISUAL_LOG
	/**
	 * Adds the active behavior, state tree, target, tags, montage, held inputs and nearest enemy. Must stay cheap: the Visual
	 * Logger and the debug watch call it often.
	 */
	virtual void GrabDebugSnapshot(FVisualLogEntry* Snapshot) const override;
#endif

	UFUNCTION(BlueprintPure, Category = "Evac|AI")
	AEvacCharacter* GetTarget() const
	{
		return Target;
	}

	UFUNCTION(BlueprintPure, Category = "Evac|AI")
	FVector GetLastKnownTargetLocation() const
	{
		return LastKnownTargetLocation;
	}

	UFUNCTION(BlueprintPure, Category = "Evac|AI")
	bool IsAlerted() const
	{
		return bAlerted;
	}

	UFUNCTION(BlueprintPure, Category = "Evac|AI")
	bool IsTargetVisible() const
	{
		return bTargetVisible;
	}

	FVector GetHomeLocation() const
	{
		return HomeLocation;
	}

	/** Returns the active part of the tree, outermost first, such as "Root/Combat". Empty when no tree is running. */
	UFUNCTION(BlueprintPure, Category = "Evac|AI")
	FString GetActiveBehavior() const;

	/** Null for a character without AI data, which just stands still. */
	const UEvacAIDefinition* GetAIDefinition() const;

	/** The alarm is not passed on. */
	void HearAlarm(AEvacCharacter* InTarget, const FVector& Location);

	/** Calms the character after a search that found nobody. It stays aware, so the first-hit damage bonus does not come back. */
	virtual void StandDown();

	/** Permanently stops decision-making and releases all inputs. For the end of the match. */
	void StopThinking();

	/**
	 * Presses or releases an ability input, just like a player's key. AI fights with the same abilities as the players, so the
	 * same rules and timing apply to it.
	 */
	void SetAbilityInput(const EEvacAbilityInputID Input, const bool bDown);

	bool IsAbilityInputDown(const EEvacAbilityInputID Input) const;
	void ReleaseAbilityInputs();

	/**
	 * Turns to the target while the character sees it, otherwise to where it last knew the target to be. The view cone follows, so
	 * facing the target itself would track it through walls.
	 */
	void FaceTarget();

	/** Search extent for projecting the character's own location onto the navmesh, cm. */
	static const FVector OwnPlaceExtent;

protected:
	virtual void BeginPlay() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	/** Starts the tree set in the character's data: on possession, and again when a fallen character is back up. */
	virtual void StartBrain();

	/** The reason appears in the gameplay debugger. */
	virtual void StopBrain(const FString& Reason);

	/** Subscribes to the character's events and reads its current state. */
	virtual void ListenTo(AEvacCharacter* Own);

	/** Called before another character is possessed and at the end of the match. */
	virtual void StopListening();

	/** Ignores a null attacker and a teammate. An attacker that is not a character, such as a barrel, only alerts the AI. */
	virtual void NoticeAttacker(AActor* Attacker);

	/** Does nothing when no StateTree is running: one that starts later reads the knowledge by itself. */
	void SendTreeEvent(const FGameplayTag& Event);

	/**
	 * Alerts the character to a target, which may be null. A target already in sight is not replaced. bTellOthers also alerts
	 * nearby teammates if this character was calm.
	 */
	virtual void BecomeAlerted(AEvacCharacter* InTarget, const FVector& Location, const bool bTellOthers);

	/** Whether this target is remembered no matter how long it stays out of sight. */
	virtual bool IsKeptInMind(const AEvacCharacter* Somebody) const
	{
		return false;
	}

	/** Switches targets even if the old one is still in sight. Does not alert the others. */
	void ReplaceTarget(AEvacCharacter* NewTarget, const FVector& Location, const bool bVisible);

	void SetLastKnownTargetLocation(const FVector& Location)
	{
		LastKnownTargetLocation = Location;
	}

	/** Seconds since the target was last seen or noticed. */
	double GetUnseenTime() const;

	/** Restarts the countdown to forgetting the target. */
	void RestartUnseenTime();

	/** Whether the sight sense perceives this actor right now, even if it has not been reported. */
	bool CanSeeNow(const AActor* Actor) const;

private:
	void OnMatchPhaseChanged(EEvacMatchPhase NewPhase);
	void OnPawnDownChanged();
	void OnPawnDamaged(const FGameplayEffectSpec& Spec, const float Damage);

	UFUNCTION()
	void OnTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);

	/** Null leaves the defaults. */
	void ApplySenses(const UEvacAIDefinition* Definition);

	/** Stops the tree when the character dies or falls, and restarts it when the character is back up. */
	void UpdateLife();

	/** Turns the body toward the controller's focus, or in the direction of movement if there is none. */
	void UpdateFacing(const AEvacCharacter* Own) const;

	void UpdateBlackboard();

	/** Sends the StateTree an event for each piece of knowledge that has changed since the last call. */
	void SendKnowledgeEvents();

	/**
	 * Returns the nearest living enemy in sight, null for none. Perception reports only changes, so someone who has been in view
	 * all along has to be searched for.
	 */
	AEvacCharacter* FindVisibleTarget() const;

	/** For a controller without a target: takes the nearest enemy in sight, if there is one. */
	void LookForTarget();

	/** Records whether the target is in sight and turns to it, or to the place where it was lost. */
	void SetTargetVisible(const bool bVisible);

	/** Drops a target that is gone or has been unseen for too long, and switches to someone in sight. */
	void UpdateTarget();

	UPROPERTY(VisibleAnywhere, Category = "Evac|AI")
	TObjectPtr<UStateTreeAIComponent> StateTree;

	UPROPERTY(Transient)
	TObjectPtr<UAISenseConfig_Sight> SightConfig;

	UPROPERTY(Transient)
	TObjectPtr<UAISenseConfig_Hearing> HearingConfig;

	UPROPERTY(Transient)
	TObjectPtr<AEvacCharacter> Target;

	FVector LastKnownTargetLocation = FVector::ZeroVector;
	FVector HomeLocation = FVector::ZeroVector;

	/** When the target was last seen or noticed. */
	double LastSeenTime = -1000.0;

	/** Without a target, the world time of the next look for someone in sight. */
	double NextLookTime = -1.0;

	bool bAlerted = false;
	bool bTargetVisible = false;

	/** Whether there was a target and an alarm at the last SendKnowledgeEvents call. */
	bool bSentTarget = false;
	bool bSentAlarm = false;

	/** Ability inputs held right now, one bit per input ID. */
	uint32 HeldInputs = 0;

	/** The character is dead or has fallen, and its tree is stopped. */
	bool bPawnDead = false;
};
