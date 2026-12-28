#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "EvacDoor.generated.h"

class AEvacSurvivorCharacter;
class UEvacDoorDefinition;
class UEvacInteractableComponent;
class USceneComponent;
class UStaticMeshComponent;

USTRUCT()
struct FEvacDoorOpenState
{
	GENERATED_BODY()

	/** 0: closed. 1 or -1: open, swung along the interactable's forward or against it. */
	UPROPERTY()
	int8 Side = 0;

	/** Lets a player who joins later see that the swing is long over. */
	UPROPERTY()
	double OpenedAtServerTime = 0.0;
};

/**
 * A door that is forced open once through the interaction system. Every machine swings it along the door definition's curve,
 * without physics, because a physical door would come to rest differently on each machine.
 */
UCLASS()
class AEvacDoor : public AActor
{
	GENERATED_BODY()

public:
	AEvacDoor();

	/** Also disables the interaction. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Evac|Door")
	void OpenAwayFrom(const AActor* Opener);

	/** Server only. Closes the door at once and enables the interaction again. */
	EVAC_API void ResetDoor();

	UFUNCTION(BlueprintPure, Category = "Evac|Door")
	bool IsOpen() const
	{
		return OpenState.Side != 0;
	}

	virtual void BeginPlay() override;
	virtual void Tick(const float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_OpenState();

	/** Without bSeenOpening the door goes straight to its open position, with no swing. */
	void ApplyOpenState(const bool bSeenOpening);

	/** 0 is closed, 1 is fully open, slightly above 1 is a bounce. */
	void SetSwing(const float Alpha);

	/** Returns 1 or -1, computed from the leaf's current position. */
	float GetYawSignForSide(const int32 Side) const;

	/** Null when the interaction definition is of another class. */
	const UEvacDoorDefinition* GetDoorDefinition() const;

	double GetSwingTime() const;

	UFUNCTION()
	void OnInteractionCompleted(AEvacSurvivorCharacter* Character);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Door", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> Frame;

	/** Placed on the hinge edge of the leaf. Turns around its own vertical axis. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Door", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Door", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> Leaf;

	/** Its forward points out of the front face. Its definition must be a door definition. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Door", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UEvacInteractableComponent> Interactable;

	/** Sent to the objectives. Empty: nothing is sent. */
	UPROPERTY(EditAnywhere, Category = "Evac|Door", meta = (Categories = "Objective"))
	FGameplayTag OpenedEvent;

	UPROPERTY(ReplicatedUsing = OnRep_OpenState)
	FEvacDoorOpenState OpenState;

	/** World time on this machine, s. */
	double SwingStartTime = 0.0;

	float SwingYawSign = 1.f;
	FQuat HingeClosedRotation = FQuat::Identity;
};
