#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacGameplayAbility.h"
#include "EvacGameplayAbility_Dodge.generated.h"

class AActor;

/**
 * A single dodge roll. The character is invulnerable at the start of it.
 *
 * Started by a gameplay event that carries the direction, so the server rolls the same way as the player's machine, which
 * predicts the roll. The movement is a root motion source on the character movement: predicted, replayed on corrections and
 * replicated like any other move.
 */
UCLASS()
class UEvacGameplayAbility_Dodge final : public UEvacGameplayAbility
{
	GENERATED_BODY()

public:
	UEvacGameplayAbility_Dodge();

	/**
	 * Picks the direction of the roll: along the stick, or where the body faces if the stick is at rest. Returns false if the
	 * stick is pulled back, more than MaxAngle away from the camera direction: there is no such roll. InStick is the move input
	 * in world space with a length of 0 to 1, and all the yaws are world yaws.
	 */
	static bool TryPickYaw(const FVector& InStick, const float InViewYaw, const float InBodyYaw, float& OutYaw);

	/** RollYaw is a world yaw. */
	static FGameplayEventData MakeEvent(const AActor* Dodger, const float RollYaw);

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled) override;

	/** How early the server accepts a dodge, before the cooldown is over by its own clock. */
	static constexpr float ServerCooldownTolerance = 0.15f;

	/** Largest angle between the view and the roll, degrees: stick to the side (90) rolls, back and to the side (135) does not. */
	static constexpr float MaxAngle = 112.f;

	/** Stick input below this counts as at rest; 1 is full tilt. */
	static constexpr float MinStick = 0.1f;

protected:
	virtual void OnActivationRejected() override;

private:
	UFUNCTION()
	void OnInvulnerableEnd();

	UFUNCTION()
	void OnRecovered();

	/** Removes the invulnerability tag. Safe to call more than once. */
	void ClearInvulnerable();

	/** Whether this ability has added the invulnerability tag on this machine. */
	bool bInvulnerable = false;

	/** Time of the roll before this one, for a roll that the server refuses, s. */
	float DodgeTimeBefore = 0.f;
};
