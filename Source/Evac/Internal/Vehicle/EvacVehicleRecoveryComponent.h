#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "EvacVehicleRecoveryComponent.generated.h"

class AEvacSurvivorCharacter;
class AEvacVehicle;

/**
 * Keeps the vehicle from being lost. The players can hold a button to put it back on its wheels when it lies on its side or roof,
 * and the game moves it back along its own trail when it is stuck among enemies.
 */
UCLASS(ClassGroup = (Evac))
class UEvacVehicleRecoveryComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvacVehicleRecoveryComponent();

	virtual void TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Server only. Whether the vehicle lies on its side or roof and is nearly still. */
	bool IsTipped() const
	{
		return bTipped;
	}

	/** A vehicle faster than MaxSpeedKmh is still tumbling. */
	static bool IsTippedPose(const float TiltDegrees, const float SpeedKmh, const float MaxTilt, const float MaxSpeedKmh)
	{
		return TiltDegrees > MaxTilt && SpeedKmh <= MaxSpeedKmh;
	}

	/**
	 * Server only. Where the vehicle has been in the last few minutes, oldest first, world space. If it is stuck among enemies,
	 * survivors who return to it are placed back along this trail, or they would go down again at once.
	 */
	const TArray<FVector>& GetTrail() const
	{
		return Trail;
	}

	/**
	 * Returns a unit vector toward the next point, or for the last point, from the one before it. Returns Fallback for a single
	 * point and for a way straight up or down.
	 */
	static FVector GetTrailDirection(const TArray<FVector>& Points, const int32 Point, const FVector& Fallback);

	/**
	 * Server only. Something may be standing at that point by now. People and loose objects do not count. Point is an index into
	 * GetTrail.
	 */
	bool CanFitOnTrail(const int32 Point) const;

	/** Server only, with no driver. The trail after the point is dropped. Point is an index into GetTrail. */
	void ReturnAlongTrail(const int32 Point);

	/** Server only, with no driver. Also puts the vehicle on its wheels if it has tipped over. */
	void StandStill();

	/** Broadcast on the server when the vehicle ends up on its side or roof, and when it no longer lies there. */
	FSimpleMulticastDelegate OnTippedChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Never null: only a vehicle has this component. */
	AEvacVehicle* GetVehicle() const;

	UFUNCTION()
	void OnFlipUsed(AEvacSurvivorCharacter* Character);

	/** Measured from upright. */
	float GetTiltDegrees() const;

	/** On the server, also enables the interaction that puts the vehicle back on its wheels. */
	void UpdateTipped();

	/** Both are server only. */
	void PutOnWheels();
	void PlaceAtRest(const FVector& Location, const FRotator& Rotation);

	/** Nose along the trail, level across it. Point is an index into GetTrail. */
	FRotator GetTrailRotation(const int32 Point) const;

	void RecordTrail();

	/** Server only, see GetTrail. */
	TArray<FVector> Trail;
	FTimerHandle TrailTimerHandle;

	/** Server only. Clients learn about it from the prompts at the doors and the flip spot. */
	bool bTipped = false;
};
