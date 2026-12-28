#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacGameplayAbility.h"
#include "EvacGameplayAbility_InteractFinish.generated.h"

class UEvacInteractableComponent;
class UEvacInteractionDefinition;

/**
 * The kick that opens a door after the hold, or the pickup after a press. Started by the server, because only the server knows
 * that the hold is complete. Completes the interaction at the definition's impact time, or earlier if the montage stops, so that
 * the target never stays busy.
 */
UCLASS()
class UEvacGameplayAbility_InteractFinish final : public UEvacGameplayAbility
{
	GENERATED_BODY()

public:
	UEvacGameplayAbility_InteractFinish();

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled) override;

	/** Name of the warp target for the motion warping window of a finish montage. */
	static const FName UseSpotWarpTarget;

private:
	/** SpotLocation is in world space. Turns the warping off if the spot is too far away. */
	void WarpToSpot(const FVector& SpotLocation, const float SpotYaw);

	/** ToThing is a unit vector. */
	void StepToReach(const FVector& ToThing);

	void PlayFinish(const UEvacInteractionDefinition* Definition);

	UFUNCTION()
	void OnImpact();

	UFUNCTION()
	void OnMontageEnded();

	UFUNCTION()
	void OnFinishEndTime();

	/** Only the first call has an effect. */
	void CompleteOnServer();

	UPROPERTY(Transient)
	TObjectPtr<UEvacInteractableComponent> Target;

	/** Server only. The interaction has been completed, with or without the impact. */
	bool bImpactDone = false;
};
