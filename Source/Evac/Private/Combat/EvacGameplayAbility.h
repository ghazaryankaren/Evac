#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "EvacGameplayAbility.generated.h"

class AEvacCharacter;
class AEvacSurvivorCharacter;
class UAbilityTask_PlayMontageAndWait;
class UAnimMontage;
struct FGameplayTag;

/** Checks whether time is up for an ability that both the player's machine and the server time. */
struct FEvacAbilityClock
{
	/**
	 * The server's clock starts later than the player's by the one-way latency, so what is already over for the player may look
	 * slightly short on the server. ServerTolerance allows for that. Pass 0 on the player's own machine.
	 */
	static bool IsOver(const double Elapsed, const double Duration, const double ServerTolerance)
	{
		return Elapsed >= Duration - ServerTolerance;
	}
};

/** Base class of the Evac abilities: one instance per character, and none of them can start while the character is down. */
UCLASS(Abstract)
class UEvacGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UEvacGameplayAbility();

	/** For CanActivateAbility, which runs without an instance. Null if the ability's avatar is not a character. */
	static AEvacCharacter* GetEvacCharacter(const FGameplayAbilityActorInfo* ActorInfo);

	/** Same as GetEvacCharacter, but for a survivor. Null for an enemy too. */
	static AEvacSurvivorCharacter* GetEvacSurvivor(const FGameplayAbilityActorInfo* ActorInfo);

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled) override;

protected:
	/** Makes a gameplay event with this tag start the ability. Call from the constructor. */
	void AddEventTrigger(const FGameplayTag& EventTag);

	/** Null if the ability's avatar is not a character. */
	AEvacCharacter* GetEvacCharacterFromActorInfo() const;

	/** Null if the ability's avatar is not a survivor. */
	AEvacSurvivorCharacter* GetEvacSurvivorFromActorInfo() const;

	/** Whether this is the server's copy of an ability that belongs to a remote player. */
	static bool IsServerCopy(const FGameplayAbilityActorInfo* ActorInfo);

	/**
	 * Returns false if the ability is missing something it needs (bReady is false) or the commit was refused. The ability has
	 * then already ended on both machines.
	 */
	bool CommitOrCancel(const bool bReady, const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo);

	/**
	 * The player's machine only: the server refused an ability that this machine had already started. Takes back what the start
	 * has set, such as a cooldown. May come after the ability has ended here.
	 */
	virtual void OnActivationRejected()
	{
	}

	/** Makes the character face this world yaw until the ability ends. Must be called on both the player's machine and the server. */
	void SetFacing(const float Yaw);

	/** The caller must bind its delegates and call ReadyForActivation. */
	UAbilityTask_PlayMontageAndWait* MakeMontageTask(UAnimMontage* Montage, const float Rate, const bool bStopWhenAbilityEnds);
};
