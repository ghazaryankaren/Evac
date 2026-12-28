#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvacFootstepComponent.generated.h"

class ACharacter;
class UCharacterMovementComponent;
class USkeletalMeshComponent;
class USoundBase;

/**
 * Plays a character's footsteps and landings on every machine that draws it. A step sounds when the ankle of the body mesh drops
 * below PlantHeight after rising above LiftHeight. This way any animation has footsteps without notifies in its clips, and they
 * sound where this machine shows the feet.
 */
UCLASS(ClassGroup = (Evac), meta = (BlueprintSpawnableComponent))
class UEvacFootstepComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvacFootstepComponent();

	virtual void TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	/** Tracks the speed of a fall and plays the landing at its end. */
	void UpdateFall(const ACharacter* Character, const UCharacterMovementComponent* Movement);

	/**
	 * Plays a step when a foot comes down.
	 *
	 * @param InMesh The body mesh. Null does nothing.
	 * @param InBone The ankle bone of the foot.
	 * @param InVolume How loud the step is, 0 for no sound.
	 * @param bOutLifted Whether the foot is lifted. Read and written, to remember the foot between frames.
	 */
	void UpdateFoot(const USkeletalMeshComponent* InMesh, const FName InBone, const TArray<TObjectPtr<USoundBase>>& InSounds,
		const float InVolume, bool& bOutLifted) const;

	UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
	TArray<TObjectPtr<USoundBase>> LeftSteps;

	UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
	TArray<TObjectPtr<USoundBase>> RightSteps;

	UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
	TArray<TObjectPtr<USoundBase>> Landings;

	UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
	FName LeftFoot = TEXT("foot_l");

	UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
	FName RightFoot = TEXT("foot_r");

	/** A foot is down while its ankle is lower than this above the mesh's floor, cm. A sprint keeps it as high as 7 cm. */
	UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
	float PlantHeight = 12.f;

	/** A foot is lifted once its ankle is higher than this, cm. The gap keeps a rolling foot from stepping twice. */
	UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
	float LiftHeight = 16.f;

	/** Below this speed a foot that comes down is only shuffling in place and makes no sound, cm/s. */
	UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
	float MinSpeed = 40.f;

	/** Step volume at the two speeds of SpeedRange. */
	UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
	FVector2D VolumeRange = FVector2D(0.35f, 0.9f);

	/** Walking and sprinting speed; the volume grows between them, cm/s. */
	UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
	FVector2D SpeedRange = FVector2D(150.f, 600.f);

	/** Multiplies that volume for a crouched character's steps. */
	UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
	float CrouchVolume = 0.5f;

	/** A fall slower than this lands without a sound, cm/s. */
	UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
	float MinFallSpeed = 350.f;

	/** A fall at this speed or faster lands at full volume, cm/s. */
	UPROPERTY(EditDefaultsOnly, Category = "Footsteps")
	float LoudFallSpeed = 900.f;

	bool bLeftLifted = false;
	bool bRightLifted = false;
	bool bWasFalling = false;

	/** The highest speed of the current fall, cm/s. */
	float FallSpeed = 0.f;
};
