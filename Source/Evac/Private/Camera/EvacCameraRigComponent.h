#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvacCameraRigComponent.generated.h"

class AEvacCharacter;
class AEvacSurvivorCharacter;
class UCameraComponent;
class UEvacWeaponDefinition;
class USpringArmComponent;

/**
 * Moves the camera of the survivor that the local player controls: eases it into the aiming view, starts its boom over the
 * shoulder, or closer to the body when a wall is in the way, and hides the bodies that the camera is inside. Active only while
 * that player controls the survivor.
 */
UCLASS(ClassGroup = (Evac))
class UEvacCameraRigComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvacCameraRigComponent();

	/** Sets the boom and the camera at its end. Call it before BeginPlay. */
	void SetParts(USpringArmComponent* InBoom, UCameraComponent* InCamera);

	virtual void Deactivate() override;
	virtual void TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Eases the camera to the weapon's aiming view, or back to the normal one for null. */
	void SetAimView(const UEvacWeaponDefinition* AimedWeapon);

	/** Keeps the camera in place when a crouch moves the center of the capsule by this much, cm. */
	void ShiftHeight(const float By);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Never null, because only a survivor has this component. */
	AEvacSurvivorCharacter* GetOwningSurvivor() const;

	/** Moves the start of the boom over the shoulder, or closer to the body when a wall is in the way. */
	void UpdateShoulder(const float DeltaSeconds);

	/**
	 * Returns how far out toward the shoulder the boom may start with a clear path behind it. Otherwise something thin just
	 * behind the character could pull the camera in for a moment.
	 *
	 * @param From The start of the boom above the center of the capsule.
	 * @param Out The direction from there to the shoulder.
	 * @param Room How far out there is room at all.
	 * @param Now How far out the boom starts now.
	 */
	float FindClearShoulder(const FVector& From, const FVector& Out, const float Room, const float Now) const;

	/** Hides the bodies that the camera is inside and what they hold. Their shadows stay. */
	void UpdateHiddenBodies() const;

	/**
	 * Returns how close the body is to the camera, or to what the camera has to show: the crosshair and the player's survivor.
	 */
	float GetDistanceToView(const AEvacCharacter* Body) const;

	/** Draws every body again. */
	void ShowBodies() const;

	/** A camera closer to a body than this does not draw it. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Camera", meta = (ClampMin = "0", ForceUnits = "cm"))
	float CloseCameraHide = 48.f;

	/** A hidden body is drawn again once the camera is this far from it. The gap keeps it from blinking. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Camera", meta = (ClampMin = "0", ForceUnits = "cm"))
	float CloseCameraShow = 60.f;

	/**
	 * Someone else counts as being between the camera and the player's survivor only when they are closer to the camera than the
	 * survivor by more than this. Anyone standing beside the survivor stays visible.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Camera", meta = (ClampMin = "0", ForceUnits = "cm"))
	float CloseCameraBeside = 110.f;

	UPROPERTY(Transient)
	TObjectPtr<USpringArmComponent> Boom;

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	float DefaultArmLength = 0.f;
	float DefaultFieldOfView = 0.f;
	float TargetArmLength = 0.f;
	float TargetFieldOfView = 0.f;

	/** Eased, including when a crouch moves the center of the capsule. */
	float HeightNow = 0.f;

	/** How far to the side the boom starts now, cm. Negative is to the left. */
	float ShoulderNow = 0.f;
};
