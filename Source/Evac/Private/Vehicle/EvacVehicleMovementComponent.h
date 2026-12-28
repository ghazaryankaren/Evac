#pragma once

#include "CoreMinimal.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "EvacVehicleMovementComponent.generated.h"

UCLASS()
class UEvacVehicleMovementComponent final : public UChaosWheeledVehicleMovementComponent
{
	GENERATED_BODY()

public:
	/**
	 * Server only. Brakes and parks. Without a driver the component keeps using the last input the server received, so a throttle
	 * held while getting out would keep the empty vehicle going.
	 */
	void StopForNoDriver();

	/** -1 full left to 1 full right. Valid on every machine, while the raw GetSteeringInput exists only on the driver's. */
	float GetAppliedSteering() const
	{
		return SteeringInput;
	}

	/** Call it on every machine. With the engine off there is no throttle, but the brakes and steering still work. */
	void SetEngineRunning(const bool bRunning)
	{
		bEngineRunning = bRunning;
	}

	/** Call it on every machine that simulates the body. Does nothing if the Blueprint has no assist. */
	void SetUprightAssistActive(const bool bActive);

	/** Call it on every machine. The throttle eases off near this speed. 0: no limit. */
	void SetMaxForwardSpeed(const float SpeedKmh)
	{
		MaxForwardSpeedKmh = SpeedKmh;
	}

	/** Call it on every machine. The throttle eases off near this speed. 0: no limit. */
	void SetMaxReverseSpeed(const float SpeedKmh)
	{
		MaxReverseSpeedKmh = SpeedKmh;
	}

	/** Returns the share of the throttle that is left, 1 well below the limit to 0 at it. */
	static float GetThrottleShareAtSpeed(const float ForwardSpeedKmh, const float MaxSpeedKmh);

	virtual void BeginPlay() override;

protected:
	// The base class has another UpdateState overload, which the one below would hide.
	using Super::UpdateState;

	/**
	 * Limits the throttle on both the driver's machine and the server, so that the server does not accept a throttle the client
	 * should not have sent.
	 */
	virtual void UpdateState(const float DeltaTime) override;

private:
	bool bEngineRunning = true;

	float MaxForwardSpeedKmh = 0.f;
	float MaxReverseSpeedKmh = 0.f;

	bool bUprightAssistConfigured = false;
	bool bUprightAssistActive = true;
};
