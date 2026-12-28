#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacGameplayAbility.h"
#include "EvacGameplayAbility_Interact.generated.h"

class UAbilityTask_PlayMontageAndWait;
class UEvacInteractableComponent;

/**
 * Uses an object in the world. Started by a gameplay event with the interactable as its payload. Predicted, so that a hold's
 * progress bar starts at once, but the server owns the hold timer and has the final say. If there is a finish montage, the server
 * hands over to UEvacGameplayAbility_InteractFinish.
 */
UCLASS()
class UEvacGameplayAbility_Interact final : public UEvacGameplayAbility
{
	GENERATED_BODY()

public:
	UEvacGameplayAbility_Interact();

	/**
	 * Returns the interactable of the event, null for none. Casts away the event object's const, because the ability has to
	 * change the interactable.
	 */
	static UEvacInteractableComponent* GetThing(const FGameplayEventData* EventData);

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled) override;

private:
	/** On a client, checks only what it can see locally. */
	bool IsAllowed(const bool bServer) const;

	/** SpotLocation is in world space. */
	void BeginWalk(const FVector& SpotLocation, const float SpotYaw);

	/** If the walk gave up, the target is still used if it is within reach from there. */
	UFUNCTION()
	void OnWalkDone(bool bArrived);

	void DoPress();

	/** bMoveToSpot moves the character to the use spot while the hold runs. False after a walk. */
	void BeginHold(const bool bMoveToSpot);

	/** While walking, releasing the button or the stick does not cancel the press. */
	void SetWalkingToPress(const bool bWalking);

	UFUNCTION()
	void OnHoldFinished();

	/** Server only. Returns false if the finish ability did not start. */
	bool StartFinish();

	/** Ends the ability if the hold is already done. */
	UFUNCTION()
	void OnHoldMontageEnded();

	UPROPERTY(Transient)
	TObjectPtr<UEvacInteractableComponent> Target;

	UPROPERTY(Transient)
	TObjectPtr<UAbilityTask_PlayMontageAndWait> HoldMontageTask;

	/** Server only. Whether the target is marked as in use. */
	bool bUseStarted = false;

	/** Server only. Also set when the use is handed over, so that the end of this ability does not cancel it. */
	bool bCompleted = false;

	bool bWalkingToPress = false;

	/** The hold has reached the notify that completes it, and the ability is waiting for its montage to play out. */
	bool bHoldDone = false;
};
