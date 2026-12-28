#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacGameplayAbility.h"
#include "Combat/EvacMeleeComboDefinition.h"
#include "EvacGameplayAbility_Melee.generated.h"

class AActor;
class UAbilityTask;
class UAbilityTask_PlayMontageAndWait;
class UAnimMontage;
class UEvacWeaponDefinition;

/**
 * The attacking player predicts the combo: the swing starts on their machine right away, while the server runs the same steps on
 * its own clock and replicates the montages. Only the player's machine checks a press against the combo window. An accepted press
 * reaches the server as a separate replicated event for each hit, and the server goes by the hit the press belonged to. Only the
 * server looks for targets, with a sphere in front of the attacker, and damages each one once per swing.
 */
UCLASS()
class UEvacGameplayAbility_Melee final : public UEvacGameplayAbility
{
	GENERATED_BODY()

public:
	UEvacGameplayAbility_Melee();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled) override;

private:
	enum class EPhase : uint8
	{
		/** A swing is in progress. A press inside its window queues the next hit. */
		Swinging,
		/** No next hit was queued in time: returning to the ready stance. A press within the grace period cuts this short. */
		Recovering
	};

	/** The combo must be valid and contain this hit. */
	void StartHit(const int32 Index);

	/** Ends the ability if the hit has no recovery montage. */
	void StartRecovery();

	/** The player's machine only. */
	void WaitForPress();

	void ReplaceMontageTask(UAnimMontage* Montage);
	void EndHitTasks();

	/** The player's machine only. */
	UFUNCTION()
	void OnPress(float TimeWaited);

	/** Returns the replicated event that means a press during hit AskedAfter queued the next one. There are MaxAsks of them. */
	static EAbilityGenericReplicatedEvent::Type GetAskEvent(const int32 AskedAfter);

	/** Remote player's client only. */
	void SendAsk(const int32 AskedAfter);

	/** Only on the server and for a remote player, like OnAsk. */
	void ListenForAsks();

	void StopListeningForAsks();
	void OnAsk(const int32 AskedAfter);

	UFUNCTION()
	void OnSwingEnd();

	/** Server only. The fast part of the swing begins, so the hit sweeps start. */
	UFUNCTION()
	void OnHitWindowStart();

	/** Server only. */
	UFUNCTION()
	void OnSweep(int32 ActionNumber);

	/** A hit reaction interrupted the swing, which ends the combo. */
	UFUNCTION()
	void OnSwingInterrupted();

	/** The recovery starts to blend out, so the character is free to act. */
	UFUNCTION()
	void OnRecoveryEnded();

	void SweepOnServer();

	/** World time, 0 without a world. */
	float GetNow() const;

	/** Returns the weapon's attack speed, 1 without a weapon. */
	float GetPlayRate() const;

	/** There is nothing to request after the last hit. */
	static constexpr int32 MaxAsks = UEvacMeleeComboDefinition::MaxHits - 1;

	UPROPERTY(Transient)
	TObjectPtr<const UEvacWeaponDefinition> Weapon;

	UPROPERTY(Transient)
	TObjectPtr<const UEvacMeleeComboDefinition> Combo;

	UPROPERTY(Transient)
	TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAbilityTask>> HitTasks;

	TSet<TWeakObjectPtr<AActor>> HitThisSwing;
	EPhase Phase = EPhase::Swinging;
	int32 HitIndex = 0;
	float PhaseStartTime = 0.f;
	bool bNextAsked = false;

	/** Presses that reached the server before its own swing got to their hit, one bit per hit. Applied when that hit starts. */
	uint32 PendingAsks = 0;
};
