#include "Camera/EvacCameraBoomComponent.h"

float UEvacCameraBoomComponent::GetNextLength(const float Held, const float Free, const float DeltaTime, const float Speed)
{
	// The last bit is covered at once, cm, because the engine tells a free camera from a blocked one by its exact location.
	constexpr float LastStretch = 1.f;
	if (Held < 0.f || Free <= Held)
	{
		return Free;
	}
	const float Next = FMath::FInterpTo(Held, Free, DeltaTime, Speed);
	return Free - Next < LastStretch ? Free : Next;
}

FVector UEvacCameraBoomComponent::BlendLocations(const FVector& DesiredArmLocation, const FVector& TraceHitLocation,
	const bool bHitSomething, const float DeltaTime)
{
	const FVector Origin = GetComponentLocation() + TargetOffset;
	const FVector ToDesired = DesiredArmLocation - Origin;
	const float Wanted = ToDesired.Size();
	const float Free = bHitSomething ? FMath::Min(Wanted, static_cast<float>(FVector::Dist(Origin, TraceHitLocation))) : Wanted;
	HeldLength = GetNextLength(HeldLength, Free, DeltaTime, ReturnSpeed);
	return HeldLength >= Wanted ? DesiredArmLocation : Origin + ToDesired.GetSafeNormal() * HeldLength;
}
