#include "Vehicle/EvacVehicleMovementComponent.h"

#include "EvacWorldHelpers.h"

void UEvacVehicleMovementComponent::StopForNoDriver()
{
	SetThrottleInput(0.f);
	SetSteeringInput(0.f);
	SetBrakeInput(1.f);
	SetHandbrakeInput(true);
	SetParked(true);

	// A vehicle without a local controller drives with this input. It replicates to every client.
	ReplicatedState.SteeringInput = 0.f;
	ReplicatedState.ThrottleInput = 0.f;
	ReplicatedState.BrakeInput = 1.f;
	ReplicatedState.HandbrakeInput = 1.f;
	ReplicatedState.RollInput = 0.f;
	ReplicatedState.PitchInput = 0.f;
	ReplicatedState.YawInput = 0.f;
}

void UEvacVehicleMovementComponent::BeginPlay()
{
	Super::BeginPlay();
	// Wheels must not roll over characters. A dead enemy's capsule lets vehicles through, but it would still block the wheel
	// traces.
	WheelTraceCollisionResponses.Pawn = ECR_Ignore;
	bUprightAssistConfigured = TorqueControl.Enabled && TargetRotationControl.Enabled;
	bUprightAssistActive = bUprightAssistConfigured;
}

void UEvacVehicleMovementComponent::SetUprightAssistActive(const bool bActive)
{
	if (!bUprightAssistConfigured || bActive == bUprightAssistActive)
	{
		return;
	}
	bUprightAssistActive = bActive;
	TorqueControl.Enabled = bActive;
	TargetRotationControl.Enabled = bActive;
	// The simulation reads cached copies of these settings through pointers, and these calls refresh them.
	TorqueControl.GetTorqueControlConfig();
	TargetRotationControl.GetTargetRotationControlConfig();
}

float UEvacVehicleMovementComponent::GetThrottleShareAtSpeed(const float ForwardSpeedKmh, const float MaxSpeedKmh)
{
	if (MaxSpeedKmh <= 0.f)
	{
		return 1.f;
	}
	// The throttle eases off within this range below the limit.
	constexpr float EaseKmh = 5.f;
	return FMath::Clamp((MaxSpeedKmh - ForwardSpeedKmh) / EaseKmh, 0.f, 1.f);
}

void UEvacVehicleMovementComponent::UpdateState(const float DeltaTime)
{
	Super::UpdateState(DeltaTime);

	if (!bEngineRunning)
	{
		ThrottleInput = 0.f;
	}
	else if (ThrottleInput > 0.f)
	{
		// In the reverse gear the throttle drives backward and the forward speed is negative. The brakes stay as they are.
		const float ForwardKmh = GetForwardSpeed() * UE::Evac::CmPerSecondToKmh;
		if (GetTargetGear() < 0)
		{
			ThrottleInput *= GetThrottleShareAtSpeed(-ForwardKmh, MaxReverseSpeedKmh);
		}
		else
		{
			ThrottleInput *= GetThrottleShareAtSpeed(ForwardKmh, MaxForwardSpeedKmh);
		}
	}
}
