#pragma once

#include "CoreMinimal.h"
#include "Vehicle/EvacRideable.h"
#include "WheeledVehiclePawn.h"
#include "EvacVehicle.generated.h"

class AEvacCharacter;
class AEvacSurvivorCharacter;
class APlayerController;
class UCameraComponent;
class UEvacFuelTankComponent;
class UEvacInteractableComponent;
class UEvacRunOverComponent;
class UEvacTurretComponent;
class UEvacVehicleDefinition;
class UEvacVehicleLockComponent;
class UEvacVehicleMovementComponent;
class UEvacVehicleRecoveryComponent;
class UEvacVehicleSeatsComponent;
class UInputAction;
class UInputComponent;
class UNavModifierComponent;
class UPoseableMeshComponent;
class USceneComponent;
class USpringArmComponent;
class UStaticMeshComponent;
struct FInputActionValue;

UENUM(BlueprintType)
enum class EEvacEngineState : uint8
{
	Off,
	/** The driver is turning the key; the throttle does not work yet. */
	Starting,
	Running
};

/**
 * The driver's controller possesses the vehicle, while their character sits attached to the seat with no controller. A passenger
 * keeps their own character. The players cannot win without the vehicle, so it can never be lost: it can be put back on its
 * wheels, and the can that filled its tank can be used again.
 */
UCLASS(Abstract)
class AEvacVehicle : public AWheeledVehiclePawn, public IEvacRideable
{
	GENERATED_BODY()

public:
	explicit AEvacVehicle(const FObjectInitializer& ObjectInitializer);

	/** Null when the movement component is of another class. */
	UEvacVehicleMovementComponent* GetEvacMovement() const;

	/**
	 * Fails if the vehicle is too fast or has no free spot beside it, and tells the player why. With bForced the character gets
	 * out at any speed, onto the roof if there is no other room.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Evac|Vehicle")
	bool ExitOccupant(AEvacSurvivorCharacter* Character, bool bForced = false);

	virtual bool LetOut(AEvacSurvivorCharacter* Rider, const FVector* Goal) override;
	virtual bool HasSeatFor(const AEvacCharacter* Rider) const override;
	virtual bool HasClosedCabin() const override
	{
		return false;
	}

	UEvacVehicleLockComponent* GetLock() const
	{
		return Lock;
	}

	UEvacVehicleSeatsComponent* GetSeats() const
	{
		return Seats;
	}

	/** Recovers the vehicle when it lies on its side or is stuck among enemies. */
	UEvacVehicleRecoveryComponent* GetRecovery() const
	{
		return Recovery;
	}

	/** The hold interaction that puts an overturned vehicle back on its wheels. */
	UEvacInteractableComponent* GetFlipSpot() const
	{
		return FlipSpot;
	}

	/** Does nothing without a definition. */
	UEvacTurretComponent* GetTurret() const
	{
		return Turret;
	}

	UFUNCTION(BlueprintPure, Category = "Evac|Vehicle")
	AEvacSurvivorCharacter* GetDriver() const;

	UFUNCTION(BlueprintPure, Category = "Evac|Vehicle")
	AEvacSurvivorCharacter* GetPassenger() const;

	USceneComponent* GetDriverSeat() const
	{
		return DriverSeat;
	}

	USceneComponent* GetPassengerSeat() const
	{
		return PassengerSeat;
	}

	UEvacInteractableComponent* GetDriverDoor() const
	{
		return DriverDoor;
	}

	virtual UEvacInteractableComponent* GetPassengerDoor() const override
	{
		return PassengerDoor;
	}

	/** Leads to the wheel when there is no room at the driver's door. */
	UEvacInteractableComponent* GetPassengerDriveDoor() const
	{
		return PassengerDriveDoor;
	}

	const UEvacVehicleDefinition* GetDefinition() const
	{
		return Definition;
	}

	UEvacFuelTankComponent* GetFuelTank() const
	{
		return FuelTank;
	}

	UEvacInteractableComponent* GetFuelCap() const
	{
		return FuelCap;
	}

	UFUNCTION(BlueprintPure, Category = "Evac|Fuel")
	EEvacEngineState GetEngineState() const
	{
		return EngineState;
	}

	/** Below zero when reversing. */
	UFUNCTION(BlueprintPure, Category = "Evac|Vehicle")
	float GetForwardSpeedKmh() const;

	/** Driver's machine only, 0 to 1. */
	void SetThrottle(const float Value);

	/** Driver's machine only, 0 to 1. Held at a standstill, it reverses. */
	void SetBrake(const float Value);

	/** Driver's machine only, -1 full left to 1 full right. */
	void SetSteering(const float Value);

	/** Driver's machine only. */
	void SetHandbrake(const bool bOn);

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(const float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Returns false if the character is not allowed to. Bots never drive. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Evac|Vehicle")
	EVAC_API bool BoardAsDriver(AEvacSurvivorCharacter* Character);

	/** Returns false if the character is not allowed to. A player then looks through the vehicle's camera. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Evac|Vehicle")
	bool BoardAsPassenger(AEvacSurvivorCharacter* Character);

protected:
	virtual void UnPossessed() override;

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
	/** Both are called from the constructor. */
	void CreateInteractionPoints();
	void CreateTurret();

	void OnThrottle(const FInputActionValue& Value);
	void OnBrake(const FInputActionValue& Value);
	void OnSteer(const FInputActionValue& Value);
	void OnHandbrakeStarted(const FInputActionValue& Value);
	void OnHandbrakeCompleted(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnExit(const FInputActionValue& Value);

	/** Server only. A new driver gets control and starts the engine. With no driver, the vehicle stops. */
	void OnDriverChanged();

	/** Server only. Turns the engine off and applies the brakes. */
	void StopDriving();

	/** Server only. A dry tank stops the engine, and a filled one starts it if there is a driver. */
	void OnFuelChanged(const bool bHasFuel);

	/** Server only. Needs fuel and a driver. The engine runs after EngineStartTime from the definition. */
	void StartEngine();

	/** Server only. Also applies the state on this machine. */
	void SetEngineState(const EEvacEngineState NewState);

	UFUNCTION()
	void OnRep_EngineState();

	void ApplyEngineState();

	/** Returns this machine's player if they drive or ride, otherwise null. */
	APlayerController* FindViewer() const;

	void UpdateCamera(const float DeltaSeconds);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Vehicle")
	TObjectPtr<const UEvacVehicleDefinition> Definition;

	/** 0 to 1. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Input")
	TObjectPtr<UInputAction> ThrottleAction;

	/** 0 to 1. Held at a standstill, it reverses. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Input")
	TObjectPtr<UInputAction> BrakeAction;

	/** -1 to 1, positive is right. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Input")
	TObjectPtr<UInputAction> SteerAction;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Input")
	TObjectPtr<UInputAction> HandbrakeAction;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Input")
	TObjectPtr<UInputAction> LookAction;

	/** The same button as Interact on foot. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Input")
	TObjectPtr<UInputAction> ExitAction;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UCameraComponent> Camera;

	/** Both seats are placed in each model's Blueprint. */
	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<USceneComponent> DriverSeat;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<USceneComponent> PassengerSeat;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacInteractableComponent> DriverDoor;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacInteractableComponent> PassengerDoor;

	/** Without it, a vehicle left with the driver's door against a wall could never be driven again. Placed by OnConstruction. */
	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacInteractableComponent> PassengerDriveDoor;

	/** Follows the middle of the body. */
	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacInteractableComponent> FlipSpot;

	/** Placed in the Blueprint so that the pouring animation, played from the use spot, reaches the cap. */
	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacInteractableComponent> FuelCap;

	/**
	 * Chaos keeps a vehicle's mesh out of navigation, so without this, paths would run straight through the body. Sized from the
	 * mesh in OnConstruction.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UNavModifierComponent> NavBlocker;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacFuelTankComponent> FuelTank;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacRunOverComponent> RunOver;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacVehicleLockComponent> Lock;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacVehicleRecoveryComponent> Recovery;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacVehicleSeatsComponent> Seats;

	/** The definition is set in the Blueprint. Places TurretGun and TurretPost. */
	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacTurretComponent> Turret;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UPoseableMeshComponent> TurretGun;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UStaticMeshComponent> TurretPost;

	UPROPERTY(VisibleInstanceOnly, ReplicatedUsing = OnRep_EngineState, Category = "Evac|Fuel")
	EEvacEngineState EngineState = EEvacEngineState::Off;

	FTimerHandle EngineStartTimerHandle;

	/** World time on this machine, s. */
	double LastLookTime = 0.0;

	FRotator LastCameraRotation = FRotator::ZeroRotator;
};
