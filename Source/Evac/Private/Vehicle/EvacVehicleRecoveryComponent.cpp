#include "Vehicle/EvacVehicleRecoveryComponent.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Evac.h"
#include "EvacWorldHelpers.h"
#include "Interaction/EvacInteractableComponent.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TimerManager.h"
#include "Vehicle/EvacVehicle.h"
#include "Vehicle/EvacVehicleDefinition.h"
#include "Vehicle/EvacVehicleMovementComponent.h"

UEvacVehicleRecoveryComponent::UEvacVehicleRecoveryComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// The physics thread reads the anti-tip assist settings that this component changes.
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UEvacVehicleRecoveryComponent::BeginPlay()
{
	Super::BeginPlay();
	const AEvacVehicle* Vehicle = GetVehicle();
	if (!Vehicle->HasAuthority())
	{
		return;
	}
	constexpr float SecondsBetweenPoints = 1.f;
	Vehicle->GetFlipSpot()->OnInteractionCompleted.AddDynamic(this, &UEvacVehicleRecoveryComponent::OnFlipUsed);
	Vehicle->GetFlipSpot()->SetInteractionEnabled(false);
	GetWorld()->GetTimerManager().SetTimer(TrailTimerHandle, this, &UEvacVehicleRecoveryComponent::RecordTrail, SecondsBetweenPoints,
		/*InbLoop=*/true, /*InFirstDelay=*/0.f);
}

void UEvacVehicleRecoveryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(TrailTimerHandle);
	Super::EndPlay(EndPlayReason);
}

AEvacVehicle* UEvacVehicleRecoveryComponent::GetVehicle() const
{
	return CastChecked<AEvacVehicle>(GetOwner());
}

void UEvacVehicleRecoveryComponent::TickComponent(const float DeltaTime, const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacVehicleRecoveryComponent::TickComponent);
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UpdateTipped();
}

float UEvacVehicleRecoveryComponent::GetTiltDegrees() const
{
	return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(GetOwner()->GetActorUpVector().Z, -1.f, 1.f)));
}

void UEvacVehicleRecoveryComponent::UpdateTipped()
{
	const AEvacVehicle* Vehicle = GetVehicle();
	const UEvacVehicleDefinition* Definition = Vehicle->GetDefinition();
	if (!IsValid(Definition))
	{
		return;
	}
	const float SpeedKmh = Vehicle->GetVelocity().Size() * UE::Evac::CmPerSecondToKmh;
	const bool bNowTipped = IsTippedPose(GetTiltDegrees(), SpeedKmh, Definition->FlipTiltAngle, Definition->FlipMaxSpeed);
	// Every machine that simulates the body does this from its own copy, so they agree. The assist helps while the vehicle drives
	// or tumbles, but does not lift one that lies still.
	if (UEvacVehicleMovementComponent* Movement = Vehicle->GetEvacMovement())
	{
		Movement->SetUprightAssistActive(!bNowTipped);
	}
	if (!Vehicle->HasAuthority())
	{
		return;
	}
	if (bNowTipped)
	{
		// The prompt shows over the middle of the body, and its range is measured from there.
		Vehicle->GetFlipSpot()->SetWorldLocation(Vehicle->GetMesh()->Bounds.Origin);
	}
	if (bNowTipped != bTipped)
	{
		bTipped = bNowTipped;
		UE_LOG(LogEvac, Log, TEXT("%s: %s"), *Vehicle->GetName(),
			bTipped ? TEXT("lies on its side or roof") : TEXT("is off its side or roof"));
		Vehicle->GetFlipSpot()->SetInteractionEnabled(bTipped);
		OnTippedChanged.Broadcast();
	}
}

void UEvacVehicleRecoveryComponent::OnFlipUsed(AEvacSurvivorCharacter* Character)
{
	if (!bTipped)
	{
		return;
	}
	PutOnWheels();
	UE_LOG(LogEvac, Log, TEXT("%s: put back on its wheels by %s"), *GetOwner()->GetName(), *GetNameSafe(Character));
}

void UEvacVehicleRecoveryComponent::PutOnWheels()
{
	const AEvacVehicle* Vehicle = GetVehicle();
	const UEvacVehicleDefinition* Definition = Vehicle->GetDefinition();
	// Where the nose points along the ground. On the roof, the rotator's yaw would be reversed.
	const FVector Forward = Vehicle->GetActorForwardVector().GetSafeNormal2D();
	const float Yaw = Forward.IsNearlyZero() ? Vehicle->GetActorRotation().Yaw : Forward.Rotation().Yaw;

	// The search for the ground starts this far above the middle of the body and ends this far below, cm.
	constexpr float SearchUp = 300.f;
	constexpr float SearchDown = 1000.f;
	const FVector Middle = Vehicle->GetMesh()->Bounds.Origin;
	FVector Location(Middle.X, Middle.Y, Vehicle->GetActorLocation().Z);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacVehicleFlip), /*bInTraceComplex=*/false, Vehicle);
	for (const AEvacSurvivorCharacter* Occupant : { Vehicle->GetDriver(), Vehicle->GetPassenger() })
	{
		if (IsValid(Occupant))
		{
			Params.AddIgnoredActor(Occupant);
		}
	}
	FHitResult Ground;
	if (GetWorld()->LineTraceSingleByObjectType(Ground, Middle + FVector(0.f, 0.f, SearchUp), Middle - FVector(0.f, 0.f, SearchDown),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		Location.Z = Ground.ImpactPoint.Z;
	}
	Location.Z += IsValid(Definition) ? Definition->FlipLift : 0.f;
	PlaceAtRest(Location, FRotator(0.f, Yaw, 0.f));
}

void UEvacVehicleRecoveryComponent::PlaceAtRest(const FVector& Location, const FRotator& Rotation)
{
	AEvacVehicle* Vehicle = GetVehicle();
	Vehicle->GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
	Vehicle->GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	Vehicle->SetActorLocationAndRotation(Location, Rotation, /*bSweep=*/false, /*OutSweepHitResult=*/nullptr,
		ETeleportType::TeleportPhysics);
	Vehicle->GetMesh()->WakeAllRigidBodies();
	UpdateTipped();
}

void UEvacVehicleRecoveryComponent::StandStill()
{
	const AEvacVehicle* Vehicle = GetVehicle();
	const UEvacVehicleDefinition* Definition = Vehicle->GetDefinition();
	if (!Vehicle->HasAuthority())
	{
		return;
	}
	// A vehicle still rolling over does not count as tipped yet, but it is put back too.
	if (IsValid(Definition) && GetTiltDegrees() > Definition->FlipTiltAngle)
	{
		PutOnWheels();
		return;
	}
	Vehicle->GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
	Vehicle->GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
}

FVector UEvacVehicleRecoveryComponent::GetTrailDirection(const TArray<FVector>& Points, const int32 Point, const FVector& Fallback)
{
	FVector Way = FVector::ZeroVector;
	if (Points.IsValidIndex(Point) && Points.IsValidIndex(Point + 1))
	{
		Way = Points[Point + 1] - Points[Point];
	}
	else if (Points.IsValidIndex(Point) && Points.IsValidIndex(Point - 1))
	{
		Way = Points[Point] - Points[Point - 1];
	}
	// A vehicle cannot drive straight up or down.
	return Way.GetSafeNormal2D().IsNearlyZero() ? Fallback.GetSafeNormal() : Way.GetSafeNormal();
}

FRotator UEvacVehicleRecoveryComponent::GetTrailRotation(const int32 Point) const
{
	const FVector Way = GetTrailDirection(Trail, Point, GetOwner()->GetActorForwardVector().GetSafeNormal2D());
	return FRotationMatrix::MakeFromXZ(Way, FVector::UpVector).Rotator();
}

bool UEvacVehicleRecoveryComponent::CanFitOnTrail(const int32 Point) const
{
	if (!Trail.IsValidIndex(Point))
	{
		return false;
	}
	// The bounds of the body without the lowest part, because the ground is never quite flat, cm. The half height stays above
	// zero.
	constexpr float Clearance = 60.f;
	constexpr double LeastHalfHeight = 10.0;
	const FBoxSphereBounds Local = GetVehicle()->GetMesh()->CalcLocalBounds();
	const FQuat Rotation = GetTrailRotation(Point).Quaternion();
	const FVector Center = Trail[Point] + Rotation.RotateVector(Local.Origin + FVector(0.f, 0.f, 0.5f * Clearance));
	const double HalfHeight = FMath::Max(Local.BoxExtent.Z - 0.5f * Clearance, LeastHalfHeight);
	const FVector Extent(Local.BoxExtent.X, Local.BoxExtent.Y, HalfHeight);
	FCollisionResponseParams Response(ECR_Block);
	Response.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
	Response.CollisionResponse.SetResponse(ECC_PhysicsBody, ECR_Ignore);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacVehicleTrail), /*bInTraceComplex=*/false, GetOwner());
	return !GetWorld()->OverlapBlockingTestByChannel(Center, Rotation, ECC_Vehicle, FCollisionShape::MakeBox(Extent), Params, Response);
}

void UEvacVehicleRecoveryComponent::ReturnAlongTrail(const int32 Point)
{
	const AEvacVehicle* Vehicle = GetVehicle();
	if (!Vehicle->HasAuthority() || !Trail.IsValidIndex(Point))
	{
		return;
	}
	const FRotator Rotation = GetTrailRotation(Point);
	UE_LOG(LogEvac, Log, TEXT("%s: back along its trail from %s to %s"), *Vehicle->GetName(),
		*Vehicle->GetActorLocation().ToCompactString(), *Trail[Point].ToCompactString());
	// Everything after the point leads to the enemies. The vehicle records a new trail from here.
	Trail.SetNum(Point + 1);
	// Drop height onto the wheels, cm.
	constexpr float Lift = 25.f;
	PlaceAtRest(Trail[Point] + FVector(0.f, 0.f, Lift), Rotation);
}

void UEvacVehicleRecoveryComponent::RecordTrail()
{
	// Minimum distance between points, cm, and their maximum number.
	constexpr float MinStep = 300.f;
	constexpr int32 MaxPoints = 120;
	// A vehicle leaning more than this is rolling over, and the location is not worth coming back to. Z of its up axis.
	constexpr float LeastUpright = 0.7f;
	const FVector Here = GetOwner()->GetActorLocation();
	const bool bNewPlace = Trail.IsEmpty() || FVector::Dist(Trail.Last(), Here) >= MinStep;
	if (GetOwner()->GetActorUpVector().Z < LeastUpright || !bNewPlace)
	{
		return;
	}
	Trail.Add(Here);
	if (Trail.Num() > MaxPoints)
	{
		Trail.RemoveAt(0);
	}
}
