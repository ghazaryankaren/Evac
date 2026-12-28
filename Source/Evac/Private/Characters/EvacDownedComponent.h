#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvacDownedComponent.generated.h"

class AEvacSurvivorCharacter;
class UAnimMontage;
class UEvacInteractableComponent;
class UEvacInteractionDefinition;

/** What a survivor needs to come back after a fall: the spot where a teammate lifts them, the get-up and the slow turn after it. */
UCLASS(ClassGroup = (Evac))
class UEvacDownedComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvacDownedComponent();

	/** Sets the spot where a teammate lifts the survivor. Call it before BeginPlay. InSpot must not be null. */
	void SetSpot(UEvacInteractableComponent* InSpot, const UEvacInteractionDefinition* Interaction);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Runs only right after a get-up, see GetUpTurnEaseTime. */
	virtual void TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Server only. See bGetUpOnRevive. */
	void SetGetUpOnRevive(const bool bInGetUp);

	bool IsGettingUp() const;

	/** Server only. Reviving is possible only once the ragdoll lies still, see OnBodyLaidDown. */
	void UpdateSpot();

	/** Called when the ragdoll lies still where the server laid it. Moves the revive spot to its chest. */
	void OnBodyLaidDown();

	/** Drops a get-up in progress, because the survivor goes down again. */
	void CancelGetUp();

	/** Gets up from the ground, or stands at once. */
	void ComeBack();

private:
	/** Never null: only a survivor has this component. */
	AEvacSurvivorCharacter* GetOwningSurvivor() const;

	/** The body has a new animation instance: listens to its montages again. */
	UFUNCTION()
	void OnBodyAnimInitialized();

	UFUNCTION()
	void OnMontageEnded(UAnimMontage* Montage, bool bInterrupted);

	/** Server only. A teammate has held the button over this downed survivor for long enough. */
	UFUNCTION()
	void OnLiftedBy(AEvacSurvivorCharacter* Teammate);

	/** Restores the movement when the get-up ends or its deadline passes. */
	void FinishGetUp();

	/** Brings the turn speed back up after a get-up, see GetUpTurnEaseTime. */
	void UpdateTurn();

	/** After a get-up the body turns toward the camera slowly at first and reaches full speed after this long. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Downed", meta = (ClampMin = "0", Units = "s"))
	float GetUpTurnEaseTime = 0.7f;

	/** The next revive plays the get-up, as after a teammate's help. At a checkpoint the survivor stands at once. */
	UPROPERTY(Transient, Replicated)
	bool bGetUpOnRevive = false;

	UPROPERTY(Transient)
	TObjectPtr<UEvacInteractableComponent> Spot;

	/** Where the class puts the revive spot on the capsule. While the survivor is down, the spot is at the chest of the body. */
	FTransform SpotRelative;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> GetUpMontage;

	/** Ends a get-up whose montage was interrupted. */
	FTimerHandle GetUpTimerHandle;

	/** World time when the last get-up ended, s. */
	double GetUpEndTime = 0.0;

	/** The turn rate from the class defaults, degrees per second. */
	float FullTurnRate = 0.f;
};
