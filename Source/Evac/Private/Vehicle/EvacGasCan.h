#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/Actor.h"
#include "EvacGasCan.generated.h"

class AEvacSurvivorCharacter;
class AEvacVehicle;
class UAudioComponent;
class UEvacGasCanDefinition;
class UEvacInteractableComponent;
class USkeletalMeshComponent;

UENUM(BlueprintType)
enum class EEvacGasCanState : uint8
{
	/** Full. */
	OnGround,
	Carried,
	/** Still belongs to the carrier. */
	Pouring,
	/** Cannot be picked up until the tank it filled runs dry, see Refill. */
	Empty
};

/** Carried in one hand and poured into a vehicle's tank by holding the button at the fuel cap. */
UCLASS()
class AEvacGasCan : public AActor
{
	GENERATED_BODY()

public:
	AEvacGasCan();

	UFUNCTION(BlueprintPure, Category = "Evac|Gas Can")
	EEvacGasCanState GetState() const
	{
		return State;
	}

	UFUNCTION(BlueprintPure, Category = "Evac|Gas Can")
	AEvacSurvivorCharacter* GetCarrier() const
	{
		return Carrier;
	}

	const UEvacGasCanDefinition* GetDefinition() const
	{
		return Definition;
	}

	/**
	 * Gets the current pose of a pour driven by the arms. False when the can is not pouring.
	 *
	 * @param OutCanUp How far the can is raised, 0 to 1.
	 * @param OutHand The bone of the hand that holds the can at the cap, world space.
	 * @param OutLeftHand Weight of the left hand's placement, 0 to 1.
	 * @param OutLeftHandLocation Where the left hand goes, world space.
	 */
	bool TryGetPourPose(float& OutCanUp, FTransform& OutHand, float& OutLeftHand, FVector& OutLeftHandLocation) const;

	/**
	 * Server only. Cap and FacingYaw are in world space. With bByArms the arms bring the can to the cap, see TryGetPourPose.
	 * Otherwise an animation does, and it may let go of the can, see PutDownWhilePouring.
	 */
	void StartPouring(AEvacVehicle* Tank, const FVector& Cap, const float FacingYaw, const float Hold, const bool bByArms);

	/** Whether all the fuel is out, so that letting go now loses none. */
	bool IsPouredOutByArms() const
	{
		return bPourByArms && GetFlowShare() >= 1.f;
	}

	/** Both are called on every machine by the pouring animation. */
	void NoteFlowStarted();
	void NoteFlowStopped();

	/** Share of the fuel poured, as shown on this machine, 0 to 1. 0 when the can is not pouring. */
	float GetFlowShare() const;

	/** Server only. Called by a notify in the pouring animation. The pour goes on until the hold ends or is released. */
	void PutDownWhilePouring();

	/** Server only. The button was released early. */
	void CancelPouring();

	/**
	 * Server only. The tank is full. A can poured by an animation stays in the hand until the animation puts it down or ends;
	 * otherwise the can goes to the floor at once.
	 */
	void FinishPouring();

	/** Server only. The tank that this can filled has run dry. */
	void Refill();

	/** Server only. The carrier is down. */
	void Drop();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** Uses the server's clock, so every machine is at the same point of the pour. */
	float GetPourTime() const;

	/** All three are server only. */
	void AttachToCarrier();
	void PutDownBeside(const AEvacSurvivorCharacter* From);
	void PutDownUnderHand();

	bool IsPouredByAnimation() const;

	/** Server only. The pour is over: the can leaves the hand and stands empty on the floor. */
	void EndPouring();

	/** Server only. Ends the pour if the animation that should put the empty can down is already over. */
	void EndPouringWithoutAnimation();

	void ApplyState();

	UFUNCTION()
	void OnRep_State();

	UFUNCTION()
	void OnPickedUp(AEvacSurvivorCharacter* Character);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Gas Can", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<const UEvacGasCanDefinition> Definition;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Gas Can")
	TObjectPtr<USkeletalMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Gas Can")
	TObjectPtr<UEvacInteractableComponent> Interactable;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	EEvacGasCanState State = EEvacGasCanState::OnGround;

	UPROPERTY(Replicated)
	TObjectPtr<AEvacSurvivorCharacter> Carrier;

	/** Still pouring, but the hand has already let go and the can stands on the floor. */
	UPROPERTY(ReplicatedUsing = OnRep_State)
	bool bPutDown = false;

	UPROPERTY(Replicated)
	TObjectPtr<AEvacVehicle> PourTank;

	UPROPERTY(Replicated)
	bool bPourByArms = false;

	/** Server only. The tank is full and the can is still in the hand. */
	bool bPouredOut = false;

	/** Server only. Checks whether the pouring animation is still playing. */
	FTimerHandle PouredOutTimerHandle;

	/** On this machine, the PourStartTime of the pour whose fuel is flowing, set by the pouring animation. Below 0: none yet. */
	double FlowOfPour = -1.0;

	/** World time on this machine, s. */
	double FlowStartTime = 0.0;

	float FlowSeconds = 1.f;
	bool bFlowStopped = false;

	/** World time on the server, s. */
	UPROPERTY(Replicated)
	double PourStartTime = 0.0;

	/** World space. */
	UPROPERTY(Replicated)
	FVector_NetQuantize10 PourCap = FVector::ZeroVector;

	/** World yaw that the carrier faces at the cap. */
	UPROPERTY(Replicated)
	float PourYaw = 0.f;

	UPROPERTY(Replicated)
	float PourHold = 1.f;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> PourAudio;
};
