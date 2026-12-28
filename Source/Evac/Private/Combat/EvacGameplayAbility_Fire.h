#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacAimHistory.h"
#include "Combat/EvacGameplayAbility.h"
#include "Combat/EvacShotRules.h"
#include "EvacGameplayAbility_Fire.generated.h"

class AActor;
class AEvacCharacter;
class UEvacWeaponDefinition;
class UWorld;

/**
 * The shooter's machine aims and traces the shot through its own camera and spends the round immediately, as a prediction. The
 * hits go to the server as the ability's target data, one per pellet. The server spends the round under the same prediction key,
 * checks that each hit could have come from where it sees the shooter, and only then damages the target.
 */
UCLASS()
class UEvacGameplayAbility_Fire final : public UEvacGameplayAbility
{
	GENERATED_BODY()

public:
	UEvacGameplayAbility_Fire();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled) override;

private:
	/** With an empty magazine, plays the dry-fire click and starts a reload instead. */
	void FireLocalShot();

	/** The shooter's machine: the line through the crosshair, starting level with the shooter. */
	void GetAimLine(FVector& OutStart, FVector& OutDirection) const;

	/** The shooter's machine. A miss still returns the point the shot flew to. Direction is a unit vector. */
	FHitResult TracePellet(UWorld* World, const FVector& Start, const FVector& Direction) const;

	/**
	 * Both machines: gets the shooter's own hits, or on the server the report from a remote shooter. Data holds one hit per
	 * pellet.
	 */
	void OnShotData(const FGameplayAbilityTargetDataHandle& Data, const FGameplayTag ApplicationTag);

	/**
	 * Server only. Returns the damage of one bullet or pellet, 0 if the reported hit could not have come from where the server sees
	 * the shooter. OutTarget is the character it hurts, null for nobody.
	 */
	float GetPlausibleDamage(const FHitResult& InHit, AEvacCharacter*& OutTarget) const;

	/**
	 * Server only. Applies the effects of a shot that had a round to fire, and lets enemies hear it. Returns false if that has ended
	 * the ability.
	 */
	bool ResolveShot(const TConstArrayView<const FHitResult*> Hits);

	/** Server only. Damages plausible targets and strikes any objects that were hit. Returns true if an enemy was hurt. */
	bool HurtIfPlausible(const TConstArrayView<const FHitResult*> Hits);

	/** Server only. Ignores an object well beyond the weapon's range, off the aim, behind a wall or away from the reported hit. */
	void StrikeThing(const FHitResult& Hit) const;

	/**
	 * Server only. Whether the shooter could have hit that place from where the server sees them now or saw them a moment ago. The
	 * line passes through Passed.
	 */
	bool CouldHaveHit(const FVector& Place, const TConstArrayView<const AActor*> Passed) const;

	/** Whether a hit at this location fits the aim, within the weapon's range and its widest spread. */
	bool IsOnAim(const FEvacAimHistory::FSample& Aim, const FVector& HitLocation) const;

	/** Whether no wall stands between a reported hit and the shooter. */
	bool HasClearLine(const FEvacAimHistory::FSample& Aim, const FVector& Place, const TConstArrayView<const AActor*> Passed) const;

	/**
	 * Returns false for a shot that came sooner than the weapon can fire, with some slack for reports that the network delivers
	 * in a bunch, see FEvacShotRules::TakeShot.
	 */
	bool TakeServerShot();

	UFUNCTION()
	void OnTriggerReleased(float TimeHeld);

	/** Fires the next shot of an automatic weapon, or ends the ability. */
	UFUNCTION()
	void OnNextShot();

	UPROPERTY(Transient)
	TObjectPtr<const UEvacWeaponDefinition> Weapon;

	FDelegateHandle ShotDataHandle;
	bool bTriggerHeld = false;

	/** The shooter's machine: world time at which the current shot was due, s, see FEvacShotRules::ScheduleNextShot. */
	double ShotDueTime = 0.0;

	/**
	 * How many shots the server will still accept from the shooter, and the world time of the last one. Both persist between
	 * trigger pulls. The first shot starts with a full budget, because it refills with the time since the world started.
	 */
	float ServerShotBudget = 0.f;
	double LastServerShotTime = 0.0;
};
