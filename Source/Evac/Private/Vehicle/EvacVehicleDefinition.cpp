#include "Vehicle/EvacVehicleDefinition.h"

bool UEvacVehicleDefinition::TryGetWristOnRim(const float InGripAngle, FVector& OutWrist) const
{
	const FVector Normal = SteeringRimNormal.GetSafeNormal();
	if (SteeringRimRadius <= 0.f || Normal.IsNearlyZero())
	{
		return false;
	}
	// The top of the rim is the vehicle's up axis projected onto the plane of the rim. The driver looks against the normal, so
	// their right is the normal crossed with the top.
	FVector Up = FVector::UpVector - FVector::DotProduct(FVector::UpVector, Normal) * Normal;
	if (!Up.Normalize())
	{
		Up = FVector::ForwardVector - FVector::DotProduct(FVector::ForwardVector, Normal) * Normal;
		Up.Normalize();
	}
	const FVector Right = FVector::CrossProduct(Normal, Up);
	const float Radians = FMath::DegreesToRadians(InGripAngle);
	const FVector Out = FMath::Cos(Radians) * Up + FMath::Sin(Radians) * Right;
	OutWrist = SteeringRimCenter + Out * (SteeringRimRadius + WristOut) + Normal * WristBack;
	return true;
}
