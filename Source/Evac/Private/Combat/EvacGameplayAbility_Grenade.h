#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacGameplayAbility.h"
#include "EvacGameplayAbility_Grenade.generated.h"

class UEvacGrenadeDefinition;

/**
 * The throw animation is predicted, so it plays immediately on the thrower's machine. The grenade itself belongs to the server:
 * it spawns in the throwing hand at the release and replicates to everyone, so the thrower sees it one round trip after the hand
 * lets go. Another throw has to wait for the cooldown, which each machine tracks on its own clock.
 */
UCLASS()
class UEvacGameplayAbility_Grenade final : public UEvacGameplayAbility
{
	GENERATED_BODY()

public:
	UEvacGameplayAbility_Grenade();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled) override;

	/** How early the server accepts a throw, before the cooldown is over by its own clock. */
	static constexpr float ServerCooldownTolerance = 0.3f;

protected:
	virtual void OnActivationRejected() override;

private:
	UFUNCTION()
	void OnRelease();

	UFUNCTION()
	void OnThrowDone();

	/** Server only. */
	void SpawnGrenade();

	UPROPERTY(Transient)
	TObjectPtr<const UEvacGrenadeDefinition> Grenade;

	/** The grenade has left the hand in this throw. */
	bool bReleased = false;

	/** Time of the throw before this one, for a throw that the server refuses, s. */
	float GrenadeTimeBefore = 0.f;
};
