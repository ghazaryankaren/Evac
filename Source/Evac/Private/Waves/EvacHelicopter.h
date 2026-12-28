#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Vehicle/EvacRideable.h"
#include "EvacHelicopter.generated.h"

class AEvacCharacter;
class AEvacSurvivorCharacter;
class UAudioComponent;
class UBoxComponent;
class UCameraComponent;
class UEvacInteractableComponent;
class UEvacInteractionDefinition;
class UNavModifierComponent;
class USceneComponent;
class USpringArmComponent;
class UStaticMeshComponent;

/** Computes the helicopter's position as offsets from its landing spot along its own forward and up axes. */
struct FEvacHelicopterFlight
{
	/**
	 * Returns the offset during the approach: X forward, Y up, cm. The helicopter slows down as it approaches and keeps its
	 * height for the first half of the way. SecondsLeft counts down to the touchdown, where the offset is 0. Distance and Height
	 * give the start of the approach, behind and above the pad.
	 */
	static FVector2D GetOffset(const float SecondsLeft, const float ApproachSeconds, const float Distance, const float Height);

	/**
	 * Returns the offset during the departure: X along the departure heading, Y up, cm.
	 *
	 * @param Seconds Time since the lift-off, s. The offset is 0 before it.
	 * @param ClimbSeconds Duration of the climb, s. After it the helicopter keeps rising slowly.
	 * @param LeanStart Time after the lift-off when it starts to move forward, s.
	 */
	static FVector2D GetDepartureOffset(const float Seconds, const float ClimbSeconds, const float ClimbHeight, const float Acceleration,
		const float LeanStart);
};

/**
 * The helicopter that picks up the survivors. A designer places it on the landing pad; the Blueprint child sets its meshes and
 * sound. The root is at the ground under the wheels, with the nose along its forward axis.
 *
 * The flight is not replicated: every machine flies the helicopter according to the times in the game state, so a player who
 * joins late sees it in the right place. The actor itself replicates, because the survivors are attached to its seats.
 *
 * While it stands on the pad, survivors board through the door and look through its camera; until the lift-off they can get out
 * again to help a downed teammate. It takes off once everyone is aboard (AEvacHoldPoint).
 */
UCLASS()
class AEvacHelicopter : public AActor, public IEvacRideable
{
	GENERATED_BODY()

public:
	AEvacHelicopter();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(const float DeltaSeconds) override;

	virtual UEvacInteractableComponent* GetPassengerDoor() const override
	{
		return Door;
	}

	/** Server only. */
	bool HasFreeSeat() const;

	/** Returns the time from the lift-off to the results screen, s. */
	float GetDepartureSeconds() const
	{
		return DepartureSeconds;
	}

	/** Returns how long before the touchdown the helicopter comes into sight, s. */
	float GetApproachSeconds() const
	{
		return ApproachSeconds;
	}

	/** Returns how long before the touchdown the helicopter starts to descend, s. */
	float GetDescentSeconds() const
	{
		return 0.5f * ApproachSeconds;
	}

	/** Returns the spot under the wheels on the pad, no matter where the helicopter is now. */
	FVector GetLandingLocation() const
	{
		return LandingTransform.GetLocation();
	}

	/** Returns how long before the results the screen starts fading to black, s. */
	float GetFadeSeconds() const
	{
		return FadeSeconds;
	}

	const FText& GetExitActionText() const
	{
		return ExitActionText;
	}

	/**
	 * Server only. Puts the survivor into a free seat. Returns false if there is none, if the helicopter is not standing on the pad,
	 * or if the survivor is down or already seated.
	 */
	bool Board(AEvacSurvivorCharacter* Character);

	/** Server only. Lets the survivor out at the door. Returns false if they are not inside or the helicopter is already leaving. */
	bool ExitOccupant(AEvacSurvivorCharacter* Character);

	/** Always at the only door, whatever the goal. */
	virtual bool LetOut(AEvacSurvivorCharacter* Rider, const FVector* Goal) override;

	virtual bool HasSeatFor(const AEvacCharacter* Rider) const override;
	virtual bool HasClosedCabin() const override
	{
		return true;
	}

private:
	/** Shows the helicopter and plays its engine sound, or hides and silences it. */
	void SetShown(const bool bNewShown);

	/** Turns the body's collision on or off. The server also moves out anyone standing inside it. */
	void SetBlocking(const bool bOn);

	/** Server only. Moves the characters the body landed on out to its nearest side. */
	void MoveOutOfBody();

	/** Server only. Frees the seats of survivors who have left, opens or closes the door, and seats a bot that could not get in. */
	void UpdateBoarding(const float DeltaSeconds);

	/** Places the helicopter on its approach or departure. Departed is the time since the lift-off, negative before it, s. */
	void UpdateFlight(const float SecondsLeft, const float Departed);

	/** Turns the camera away and fades out the engine as the results appear. Departed is the same as in UpdateFlight. */
	void UpdateEnding(const float Departed);

	void SpinRotors(const float DeltaSeconds);

	/**
	 * Turns a rotor around its shaft.
	 *
	 * @param Rotor Its pivot must be at the hub.
	 * @param Rest The rotor's original relative rotation.
	 * @param Axis The shaft in the rotor's local space.
	 * @param Degrees How far the rotor has turned from Rest.
	 */
	static void Spin(UStaticMeshComponent* Rotor, const FQuat& Rest, const FVector& Axis, const float Degrees);

	/** Server only. Opens the door while the helicopter is on the pad and has a free seat, closes it otherwise. */
	void UpdateDoor();

	/** Server only. Seats bots that are still outside BotBoardGrace after every player has boarded. */
	void SeatBotsLeftOutside(const float DeltaSeconds);

	/** Returns the location of a survivor's capsule center after getting out at the door. */
	FVector GetExitLocation() const;

	USceneComponent* GetSeat(const int32 Index) const
	{
		return Index == 0 ? SeatA.Get() : SeatB.Get();
	}

	UFUNCTION()
	void OnDoorUsed(AEvacSurvivorCharacter* Character);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Helicopter", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Helicopter", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> Body;

	/** Spins around TopRotorAxis. Its pivot must be at the rotor's hub. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Helicopter", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> TopRotor;

	/** Spins around TailRotorAxis. Its pivot must be at the rotor's hub. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Helicopter", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> TailRotor;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Helicopter", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAudioComponent> Engine;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Helicopter", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UEvacInteractableComponent> Door;

	/** The two survivors sit here, out of sight inside the closed cabin. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Helicopter", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> SeatA;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Helicopter", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> SeatB;

	/** The view of the survivors inside: from behind and to the side, trailing the helicopter as it flies off. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Helicopter", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Helicopter", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> Camera;

	/**
	 * Boxes in the actor's space that make the body solid on the pad: for characters, bullets, grenades and the navmesh. The mesh
	 * has only a single hull, which would cover the door as well.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Helicopter")
	TArray<FBox> Blockers;

	/** Prompt and reach of the door. */
	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter")
	TObjectPtr<const UEvacInteractionDefinition> DoorInteraction;

	/** Action text of a seated survivor's prompt, from the string table. */
	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter")
	FText ExitActionText;

	/** View direction of the camera relative to the departure heading. The arm length is set on CameraBoom. */
	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter")
	FRotator CameraAngle = FRotator(-12.f, 35.f, 0.f);

	/** How long before the end of the hold the helicopter appears and starts its approach. */
	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter", meta = (ClampMin = "1", Units = "s"))
	float ApproachSeconds = 25.f;

	/** How far behind the pad the approach starts. Far enough that nobody sees the helicopter pop in. */
	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter", meta = (ClampMin = "0", Units = "cm"))
	float ApproachDistance = 20000.f;

	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter", meta = (ClampMin = "0", Units = "cm"))
	float ApproachHeight = 3500.f;

	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter", meta = (ClampMin = "0", Units = "cm"))
	float ClimbHeight = 2500.f;

	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter", meta = (ClampMin = "0.1", Units = "s"))
	float ClimbSeconds = 4.f;

	/**
	 * How far the helicopter turns while climbing. 180 sends it back the way it came, with the low sun behind the camera.
	 * Straight ahead it would fly into the sun and the view would be washed out.
	 */
	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter", meta = (Units = "deg"))
	float DepartureTurn = 180.f;

	/** Forward acceleration once the helicopter leans into the flight, cm/s^2. */
	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter", meta = (ClampMin = "0"))
	float DepartureAcceleration = 600.f;

	/** How far the nose dips as the helicopter accelerates. */
	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter", meta = (Units = "deg"))
	float DeparturePitch = 12.f;

	/** Time from the lift-off to the results. Keep it below 14 s: after that the city below the flight path ends. */
	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter", meta = (ClampMin = "1", Units = "s"))
	float DepartureSeconds = 12.f;

	/** How long before the results the screen starts fading to black. */
	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter", meta = (ClampMin = "0.1", Units = "s"))
	float FadeSeconds = 3.5f;

	/**
	 * Once every player is inside, a bot still outside after this long is put into a seat. A bot normally boards by itself within
	 * a few seconds. This is for one that cannot reach the door, because the players would wait for it forever. A downed bot is
	 * not seated: a player has to get out and revive it.
	 */
	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter", meta = (ClampMin = "0", Units = "s"))
	float BotBoardGrace = 8.f;

	/** Shaft of the top rotor in the rotor's local space, because the rotor may be tilted on its mast. */
	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter")
	FVector TopRotorAxis = FVector::UpVector;

	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter", meta = (Units = "deg"))
	float TopRotorDegreesPerSecond = 1080.f;

	/** Shaft of the tail rotor in the rotor's local space. */
	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter")
	FVector TailRotorAxis = FVector::ForwardVector;

	UPROPERTY(EditAnywhere, Category = "Evac|Helicopter", meta = (Units = "deg"))
	float TailRotorDegreesPerSecond = 1800.f;

	/** Collision components created from Blockers. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBoxComponent>> BlockerBoxes;

	/** Cuts the boxes out of the navmesh while the body is solid, so that the AI walks around it. */
	UPROPERTY()
	TObjectPtr<UNavModifierComponent> NavBlocker;

	bool bBlocking = false;

	/** Server only: the survivors in seat A and seat B. Null for a free seat. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AEvacSurvivorCharacter>> Occupants;

	/** Transform where the helicopter was placed, standing on the pad. */
	FTransform LandingTransform;

	/** Original rotations of the rotors and how far they have turned since. */
	FQuat TopRotorRest = FQuat::Identity;
	FQuat TailRotorRest = FQuat::Identity;
	float TopRotorDegrees = 0.f;
	float TailRotorDegrees = 0.f;

	bool bShown = true;

	/** How long every player has been inside while a bot is still outside, s. */
	float BotOutsideSeconds = 0.f;
};
