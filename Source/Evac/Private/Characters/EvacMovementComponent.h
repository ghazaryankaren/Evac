#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EvacMovementComponent.generated.h"

class AEvacCharacter;
class UObject;

/**
 * Character movement with a predicted sprint, a slower aimed walk, walk zones, a facing override and a way for teammates to pass
 * through each other.
 *
 * The sprint and the aim are flags in every saved move, so the owning client and the server compute the same speed for that move.
 * A gameplay effect or an ability tag that changes the speed would not travel with the moves, and under latency the server would
 * pull the character back.
 */
UCLASS()
class UEvacMovementComponent final : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UEvacMovementComponent();

	using Super::ClientAdjustPosition_Implementation;

	/** Requests the sprint. Called by the input on the owning client, and by the server when it reads a move. */
	void SetSprintRequested(const bool bRequested)
	{
		bSprintRequested = bRequested;
	}

	bool IsSprintRequested() const
	{
		return bSprintRequested;
	}

	/** Slows the character to the aiming speed of the weapon in hand. Called by the aim ability; the server follows each move. */
	void SetAimRequested(const bool bRequested)
	{
		bAimRequested = bRequested;
	}

	bool IsAimRequested() const
	{
		return bAimRequested;
	}

	/**
	 * For other clients. Takes the acceleration that the server sent. Without it the engine guesses it from the velocity, and a
	 * character still sliding after the player released the stick would look like it was being pushed.
	 */
	void SetSimulatedAcceleration(const FVector& InAcceleration);

	/** Returns how far the ground is below the falling capsule, cm. 0 when not falling. Traces at most once per frame. */
	float GetGroundDistance() const;

	/**
	 * Turns the character to Yaw instead of the camera, for example to face a door they are pushing. Call it on both the owning
	 * client and the server. Owner is the object that asks; only that object can end the override.
	 */
	void SetFacingOverride(const UObject* Owner, const float Yaw);

	/** Ends the override if this owner still holds it: another ability may have taken it over. */
	void ClearFacingOverride(const UObject* Owner);

	bool HasFacingOverride() const
	{
		return FacingOverrideOwner.IsValid();
	}

	/** Server only. AI with nothing to look at turns along its path. A player's character always turns with the camera. */
	void SetTurnsWithMovement(const bool bTurns);

	/** Keeps the body from turning while it falls, lies and gets up. Call it on every machine. */
	void SetTurningLocked(const bool bLocked);

	/**
	 * Lets this survivor and the others walk through each other while at least one asker needs it, so that a teammate standing on
	 * a use spot does not block it. Call it on every machine, or the moves get corrected. After the last asker is done, the
	 * survivors stay passable until they no longer overlap.
	 */
	void SetPassesTeammates(const UObject* Asker, const bool bPasses);

	bool CanPassTeammates() const
	{
		return PassAskers.Num() > 0;
	}

	virtual void TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual float GetMaxSpeed() const override;
	virtual void PhysicsRotation(const float DeltaTime) override;
	virtual void UpdateFromCompressedFlags(const uint8 Flags) override;
	virtual bool ClientUpdatePositionAfterServerUpdate() override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual void UpdateProxyAcceleration() override;

	/** Whether a walk zone slows this character now. Zones apply to survivors, including the bot, but not to enemies. */
	bool IsInWalkZone() const;

	/** A character does not push a vehicle, or a teammate would roll it away under the driver. Loose objects are pushed. */
	virtual void ApplyImpactPhysicsForces(const FHitResult& Impact, const FVector& ImpactAcceleration,
		const FVector& ImpactVelocity) override;

	/**
	 * For AI. Follows paths like a player who pushes the stick this far, 0 to 1: 1 runs, less than half walks. The speed and the
	 * gait follow from the input on every machine. 0 gives path following back to the engine, which sets the velocity directly.
	 */
	void SetPathPace(const float Share);

	virtual void RequestPathMove(const FVector& MoveInput) override;

	/**
	 * Owning client only. A correction does not move a character that sits in a vehicle, because the seat places them. A
	 * correction for a move on the way to the door arrives right after the attachment and would turn the passenger the way they
	 * were walking.
	 */
	virtual void ClientAdjustPosition_Implementation(float TimeStamp, FVector NewLoc, FVector NewVel,
		FMovementBaseInterfaceData* NewMovementBaseInterfaceData, FName NewBaseBoneName, bool bHasBase, bool bBaseRelativePosition,
		uint8 ServerMovementMode, TOptional<FRotator> OptionalRotation = TOptional<FRotator>()) override;

protected:
	/** Runs on the server for every move of a remote player, and on their own machine for every replayed one. */
	virtual void MoveAutonomous(const float ClientTimeStamp, const float DeltaTime, const uint8 CompressedFlags,
		const FVector& NewAccel) override;

private:
	/**
	 * Whether the sprint speed applies now. Correct only on the owning client and on the server. Other clients run no moves, so
	 * their animation has to read the velocity instead.
	 */
	bool IsSprinting() const;

	/** Returns the share of the normal speed left to a character who aims or carries a gas can. 1 for neither. */
	float GetLoadSpeedShare() const;

	bool CanSprintInCurrentState() const;

	/** The only place that writes the engine's two flags for turning the body, apart from the constructor. */
	void UpdateTurning();

	/**
	 * Lets the other survivors through while requested, and makes them solid again once they are apart, see SetPassesTeammates.
	 */
	void UpdatePassing();

	static void SetLetThrough(AEvacCharacter* Own, AEvacCharacter* Other, const bool bThrough);

	/** Whether two survivors overlap, or are so close that they would be thrown apart. */
	static bool AreTogether(const AEvacCharacter* Own, const AEvacCharacter* Other);

	/** MaxWalkSpeed is the normal running speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Sprint", meta = (AllowPrivateAccess = "true", ClampMin = "0", Units = "cm/s"))
	float SprintSpeed = 650.f;

	/** Sprinting works only within this angle from where the character faces. Sideways and backward it stays a run. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Sprint", meta = (AllowPrivateAccess = "true", ClampMin = "0", ClampMax = "180", Units = "deg"))
	float SprintMaxAngle = 50.f;

	/** Speed in a walk zone without the sprint button. With it, the normal run. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Walk Zone", meta = (AllowPrivateAccess = "true", ClampMin = "0", Units = "cm/s"))
	float WalkZoneSpeed = 180.f;

	/** How far down GetGroundDistance traces: farther than any jump in the game. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Animation", meta = (ClampMin = "0", Units = "cm"))
	float GroundTraceDistance = 1000.f;

	bool bSprintRequested = false;
	bool bAimRequested = false;

	/** See SetTurnsWithMovement and SetTurningLocked. */
	bool bTurnsWithMovement = false;
	bool bTurningLocked = false;

	/** For other clients, the value from SetSimulatedAcceleration. */
	bool bHasSimulatedAcceleration = false;
	FVector SimulatedAcceleration = FVector::ZeroVector;

	TWeakObjectPtr<const UObject> FacingOverrideOwner;
	float FacingOverrideYaw = 0.f;

	/** The current askers of SetPassesTeammates. */
	TArray<TWeakObjectPtr<const UObject>> PassAskers;

	TArray<TWeakObjectPtr<AEvacCharacter>> PassedThrough;

	/** See SetPathPace. 0: the engine sets the velocity. */
	float PathPace = 0.f;

	/** The engine's own setting, restored when the pace ends. */
	bool bAccelerationForPathsBeforePace = false;

	/** The last result of GetGroundDistance and its frame. */
	mutable float CachedGroundDistance = 0.f;
	mutable uint64 CachedGroundDistanceFrame = 0;
};
