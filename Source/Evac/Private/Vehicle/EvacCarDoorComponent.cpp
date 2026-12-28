#include "Vehicle/EvacCarDoorComponent.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/World.h"
#include "Vehicle/EvacVehicle.h"

float FEvacCarDoorSwing::GetOpenAmount(const float Seconds, const float OpenSeconds, const float HoldSeconds, const float CloseSeconds)
{
	if (Seconds <= 0.f)
	{
		return 0.f;
	}
	if (Seconds < OpenSeconds)
	{
		const float Alpha = Seconds / FMath::Max(OpenSeconds, UE_SMALL_NUMBER);
		return 1.f - FMath::Square(1.f - Alpha);
	}
	float Left = Seconds - OpenSeconds;
	if (Left < HoldSeconds)
	{
		return 1.f;
	}
	Left -= HoldSeconds;
	if (Left < CloseSeconds)
	{
		return 1.f - FMath::SmoothStep(0.f, 1.f, Left / FMath::Max(CloseSeconds, UE_SMALL_NUMBER));
	}
	return 0.f;
}

UEvacCarDoorComponent::UEvacCarDoorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	SetMobility(EComponentMobility::Movable);
}

void UEvacCarDoorComponent::BeginPlay()
{
	Super::BeginPlay();
	Rest = GetRelativeRotation().Quaternion();
	LastSitter = GetSitter();
}

AEvacSurvivorCharacter* UEvacCarDoorComponent::GetSitter() const
{
	const AEvacVehicle* Vehicle = Cast<AEvacVehicle>(GetOwner());
	if (!IsValid(Vehicle))
	{
		return nullptr;
	}
	return Seat == EEvacCarDoorSeat::Driver ? Vehicle->GetDriver() : Vehicle->GetPassenger();
}

void UEvacCarDoorComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const double Now = GetWorld()->GetTimeSeconds();
	AEvacSurvivorCharacter* Sitter = GetSitter();
	if (Sitter != LastSitter.Get())
	{
		LastSitter = Sitter;
		// The door swings open again from its current position, without a jump. Opening follows 1 - (1 - a)^2, so a door open by
		// A is at a = 1 - sqrt(1 - A) of the opening.
		const float Current = SwingStart >= 0.0
			? FEvacCarDoorSwing::GetOpenAmount(static_cast<float>(Now - SwingStart), OpenSeconds, HoldSeconds, CloseSeconds)
			: 0.f;
		SwingStart = Now - (1.f - FMath::Sqrt(FMath::Clamp(1.f - Current, 0.f, 1.f))) * OpenSeconds;
	}
	if (SwingStart < 0.0)
	{
		return;
	}
	const float Seconds = static_cast<float>(Now - SwingStart);
	const float Amount = FEvacCarDoorSwing::GetOpenAmount(Seconds, OpenSeconds, HoldSeconds, CloseSeconds);
	SetRelativeRotation(Rest * FQuat(FVector::UpVector, FMath::DegreesToRadians(OpenAngle * Amount)));
	if (Seconds >= OpenSeconds + HoldSeconds + CloseSeconds)
	{
		SetRelativeRotation(Rest);
		SwingStart = -1.0;
	}
}
