#pragma once

#include "CoreMinimal.h"
#include "EvacAnimTypes.generated.h"

class UAnimSequence;
class UPoseSearchDatabase;

/** Direction of movement relative to where the character is facing. */
UENUM()
enum class EEvacCardinalDirection : uint8
{
	Forward,
	Right,
	Backward,
	Left
};

UENUM()
enum class EEvacGait : uint8
{
	/** Light movement input, or the pace in a walk zone. */
	Walk,
	Run,
	/** Forward only. */
	Sprint,
	/** The same speed in every direction. */
	Crouch
};

/**
 * How the root yaw offset changes. The offset turns the lower body relative to the capsule, so the feet stay planted while the
 * character turns with the camera, until a turn-in-place animation catches up.
 */
UENUM()
enum class EEvacRootYawOffsetMode : uint8
{
	/** The offset returns to 0 and the feet follow the body. For moving and being in the air. */
	BlendOut,
	Hold,
	/** The offset grows opposite to the body's rotation. For standing. */
	Accumulate
};

USTRUCT(BlueprintType)
struct FEvacCardinalAnimations
{
	GENERATED_BODY()

	/** Null if the animation for this direction is not set. */
	UAnimSequence* Get(const EEvacCardinalDirection Direction) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Forward;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Right;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Backward;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Left;
};

USTRUCT(BlueprintType)
struct FEvacTurnInPlaceAnimations
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Left90;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Left180;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Right90;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> Right180;
};

USTRUCT(BlueprintType)
struct FEvacMotionClips
{
	GENERATED_BODY()

	/** Angle is measured from forward, -180 to 180 degrees. A diagonal uses the speed of its forward or backward part. */
	float GetSpeedToward(const float Angle) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UPoseSearchDatabase> Database;

	/**
	 * The forward speed at which the loops were recorded. Survivors move at a different speed, so the search scales their
	 * trajectory to this one, and the play rate and stride make up the difference.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "0", Units = "cm/s"))
	float Speed = 0.f;

	/** Same as Speed, but sideways. 0 means the forward speed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "0", Units = "cm/s"))
	float SideSpeed = 0.f;

	/** Same as Speed, but backward. 0 means the forward speed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "0", Units = "cm/s"))
	float BackSpeed = 0.f;
};

/** Clips for each gait. A gait without a database falls back to a slower one. */
USTRUCT(BlueprintType)
struct FEvacMotionSet
{
	GENERATED_BODY()

	const FEvacMotionClips& Pick(const float IntendedSpeed, const bool bCrouched) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	FEvacMotionClips Walk;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	FEvacMotionClips Run;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	FEvacMotionClips Sprint;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	FEvacMotionClips Crouch;

	/** The run clips are used from this speed up, halfway between the walk and the run. */
	static constexpr float RunFrom = 290.f;

	/** The sprint clips are used from this speed up, halfway between the run and the sprint. */
	static constexpr float SprintFrom = 525.f;
};

/** Pure direction math, kept apart from the animation instances so that tests can check it. */
namespace UE::Evac::Anim
{
	/** Forward 0, right 90, backward 180, left -90. */
	float GetCardinalAngle(const EEvacCardinalDirection Direction);

	EEvacCardinalDirection GetOppositeDirection(const EEvacCardinalDirection Direction);

	/**
	 * Returns the cardinal direction closest to Angle. The sector of the current direction is wider by DeadZone degrees on each
	 * side, so diagonal movement does not switch the animation every frame.
	 *
	 * @param Angle Degrees from forward, -180 to 180.
	 * @param Current The direction on the previous frame.
	 * @param bKeepCurrent False when the movement is just starting: the current direction gets no wider sector then.
	 */
	EEvacCardinalDirection SelectCardinalDirection(const float Angle, const float DeadZone, const EEvacCardinalDirection Current,
		const bool bKeepCurrent);
}
