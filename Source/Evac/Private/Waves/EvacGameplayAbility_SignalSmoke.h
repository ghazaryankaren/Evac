#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacGameplayAbility.h"
#include "EvacGameplayAbility_SignalSmoke.generated.h"

/**
 * The survivor who called the helicopter turns to the pad and throws a smoke can onto it. The hold point grants the ability for a
 * single use, with itself as the source object. The server activates it on the thrower's machine too, so the animation plays
 * there. The can belongs to the server and flies to the landing spot no matter where the survivor is looking.
 */
UCLASS()
class UEvacGameplayAbility_SignalSmoke final : public UEvacGameplayAbility
{
	GENERATED_BODY()

public:
	UEvacGameplayAbility_SignalSmoke();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled) override;

private:
	/** The body faces the pad or the time for turning has run out: the throw starts either way. */
	UFUNCTION()
	void OnTurned(bool bArrived);

	/** The hand lets go: the server spawns the can. */
	UFUNCTION()
	void OnRelease();

	UFUNCTION()
	void OnThrowDone();

	/** World yaw from the thrower to the pad, degrees. */
	float PadYaw = 0.f;

	bool bReleased = false;
};
