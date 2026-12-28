#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EvacVehicleDefinition.generated.h"

class UAnimMontage;
class USoundBase;

/**
 * The engine, gears and wheels are set up on the Chaos movement component in the Blueprint, where the editor's vehicle tools work
 * with them.
 */
UCLASS(BlueprintType, Const)
class UEvacVehicleDefinition final : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/**
	 * OutWrist is in vehicle space. InGripAngle is clockwise from the top of the rim as the driver sees it. False without a rim.
	 */
	bool TryGetWristOnRim(const float InGripAngle, FVector& OutWrist) const;

	/** Share of the damage from a hit on the vehicle that the nearest occupant takes. */
	UPROPERTY(EditDefaultsOnly, Category = "Occupants", meta = (ClampMin = "0", ClampMax = "1"))
	float CabinDamageMultiplier = 0.5f;

	/** 0: no limit. Above the default, a vehicle passes the road ambushes before they matter. */
	UPROPERTY(EditDefaultsOnly, Category = "Driving", meta = (ClampMin = "0", Units = "km/h"))
	float MaxSpeed = 60.f;

	/** 0: no limit. */
	UPROPERTY(EditDefaultsOnly, Category = "Driving", meta = (ClampMin = "0", Units = "km/h"))
	float MaxReverseSpeed = 20.f;

	/** Above this speed enemies are hit. Below it they are pushed aside, and so are survivors at any speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Driving", meta = (ClampMin = "0", Units = "km/h"))
	float RunOverSpeed = 20.f;

	UPROPERTY(EditDefaultsOnly, Category = "Driving", meta = (ClampMin = "0"))
	float RunOverDamagePerKmh = 10.f;

	/** Minimum sideways speed of a push. Someone in the middle of the path is pushed as fast as it takes to clear the body. */
	UPROPERTY(EditDefaultsOnly, Category = "Driving", meta = (ClampMin = "0", Units = "cm/s"))
	float RunOverPushSpeed = 450.f;

	/** How far ahead to look for characters to push, as time at the current speed: the push has to come before the bumper. */
	UPROPERTY(EditDefaultsOnly, Category = "Driving", meta = (ClampMin = "0", Units = "s"))
	float RunOverPushLookAhead = 0.4f;

	/**
	 * How fast enemies are assumed to run at the vehicle. The search reaches that much farther ahead, so that they are hit before
	 * the body touches them.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Driving", meta = (ClampMin = "0", Units = "cm/s"))
	float RunOverEnemyApproachSpeed = 650.f;

	/** Upward speed of a push. In the air there is no friction to stop the character. */
	UPROPERTY(EditDefaultsOnly, Category = "Driving", meta = (ClampMin = "0", Units = "cm/s"))
	float RunOverPushHop = 250.f;

	/** One of these plays together with one of RunOverMetalSounds. */
	UPROPERTY(EditDefaultsOnly, Category = "Driving")
	TArray<TObjectPtr<USoundBase>> RunOverBodySounds;

	UPROPERTY(EditDefaultsOnly, Category = "Driving")
	TArray<TObjectPtr<USoundBase>> RunOverMetalSounds;

	/** Volume at RunOverSpeed. At twice that speed it is 1.5 times as loud. */
	UPROPERTY(EditDefaultsOnly, Category = "Driving", meta = (ClampMin = "0"))
	float RunOverVolume = 1.f;

	UPROPERTY(EditDefaultsOnly, Category = "Exit", meta = (ClampMin = "0", Units = "km/h"))
	float ExitSpeedLimit = 10.f;

	/** Where the driver may stand after getting out, in vehicle space with yaw only. Tried in order. */
	UPROPERTY(EditDefaultsOnly, Category = "Exit")
	TArray<FVector> DriverExitOffsets = {
		FVector(20.f, -170.f, 100.f), FVector(20.f, 170.f, 100.f), FVector(-350.f, 0.f, 100.f), FVector(350.f, 0.f, 100.f)
	};

	/** Same for the passenger, with their own side first. */
	UPROPERTY(EditDefaultsOnly, Category = "Exit")
	TArray<FVector> PassengerExitOffsets = {
		FVector(20.f, 170.f, 100.f), FVector(20.f, -170.f, 100.f), FVector(-350.f, 0.f, 100.f), FVector(350.f, 0.f, 100.f)
	};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Exit")
	FText ExitActionText;

	/** Shown instead of ExitActionText above ExitSpeedLimit, and when the server refuses an exit because of the speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Exit")
	FText ExitTooFastText;

	UPROPERTY(EditDefaultsOnly, Category = "Exit")
	FText ExitNoRoomText;

	/** How far below an exit spot the ground may be. */
	UPROPERTY(EditDefaultsOnly, Category = "Exit", meta = (ClampMin = "0", Units = "cm"))
	float ExitGroundTraceDistance = 300.f;

	/** Tilted more than this and slower than FlipMaxSpeed, the vehicle counts as overturned. */
	UPROPERTY(EditDefaultsOnly, Category = "Flip", meta = (ClampMin = "0", ClampMax = "180", Units = "deg"))
	float FlipTiltAngle = 60.f;

	/** See FlipTiltAngle. */
	UPROPERTY(EditDefaultsOnly, Category = "Flip", meta = (ClampMin = "0", Units = "km/h"))
	float FlipMaxSpeed = 5.f;

	/** How high above the ground the vehicle is put upright. From there it drops onto its wheels. */
	UPROPERTY(EditDefaultsOnly, Category = "Flip", meta = (ClampMin = "0", Units = "cm"))
	float FlipLift = 60.f;

	UPROPERTY(EditDefaultsOnly, Category = "Camera", meta = (ClampMin = "0", Units = "s"))
	float CameraRecenterDelay = 1.5f;

	/** An interpolation speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Camera", meta = (ClampMin = "0"))
	float CameraRecenterSpeed = 3.f;

	/**
	 * For the gunner, at the end of the boom, so that the gun does not cover the crosshair. Others keep the Blueprint's offset.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	FVector GunnerCameraOffset = FVector(0.f, 95.f, 200.f);

	UPROPERTY(EditDefaultsOnly, Category = "Camera", meta = (ClampMin = "-89", ClampMax = "89", Units = "deg"))
	float CameraRestPitch = -12.f;

	/**
	 * The driver's prompt when the tank is empty. It has to say what to do, or a player may think the vehicle is not drivable.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Fuel")
	FText NoFuelText;

	/**
	 * The pouring montage works only if the feet are at most this far below the fuel cap. If they are lower, the arms bring the
	 * can to the cap instead.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Fuel", meta = (ClampMin = "0", Units = "cm"))
	float AnimatedPourCapHeight = 130.f;

	UPROPERTY(EditDefaultsOnly, Category = "Fuel", meta = (ClampMin = "1", Units = "m"))
	float FullTankDistance = 2000.f;

	/** Played on the driver. */
	UPROPERTY(EditDefaultsOnly, Category = "Engine")
	TObjectPtr<UAnimMontage> EngineStartMontage;

	UPROPERTY(EditDefaultsOnly, Category = "Engine")
	TObjectPtr<USoundBase> EngineStartSound;

	UPROPERTY(EditDefaultsOnly, Category = "Engine", meta = (ClampMin = "0", Units = "s"))
	float EngineStartTime = 1.2f;

	/** In vehicle space, the normal toward the driver. With a zero radius the hands stay where the seated animation puts them. */
	UPROPERTY(EditDefaultsOnly, Category = "Driver's Hands")
	FVector SteeringRimCenter = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly, Category = "Driver's Hands")
	FVector SteeringRimNormal = FVector(-1.f, 0.f, 0.f);

	UPROPERTY(EditDefaultsOnly, Category = "Driver's Hands", meta = (ClampMin = "0", Units = "cm"))
	float SteeringRimRadius = 0.f;

	/** Where the hands hold the rim with the wheel straight, clockwise from its top as the driver sees it. */
	UPROPERTY(EditDefaultsOnly, Category = "Driver's Hands", meta = (Units = "deg"))
	float LeftGripAngle = -60.f;

	UPROPERTY(EditDefaultsOnly, Category = "Driver's Hands", meta = (Units = "deg"))
	float RightGripAngle = 60.f;

	/**
	 * Clockwise when steering right, matching how the seated animation turns the arms. The wheel mesh does not turn, so the hands
	 * slide along the rim.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Driver's Hands", meta = (Units = "deg"))
	float GripTurnAtFullSteering = 60.f;

	/** Offset of the wrist from its grip: toward the driver, and away from the center of the rim. */
	UPROPERTY(EditDefaultsOnly, Category = "Driver's Hands", meta = (Units = "cm"))
	float WristBack = 4.f;

	UPROPERTY(EditDefaultsOnly, Category = "Driver's Hands", meta = (Units = "cm"))
	float WristOut = 5.f;
};
