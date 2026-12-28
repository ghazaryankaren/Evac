#include "Camera/EvacCameraRigComponent.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/World.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "World/EvacCharacterSubsystem.h"

UEvacCameraRigComponent::UEvacCameraRigComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	bAutoActivate = false;
}

void UEvacCameraRigComponent::SetParts(USpringArmComponent* InBoom, UCameraComponent* InCamera)
{
	Boom = InBoom;
	Camera = InCamera;
}

void UEvacCameraRigComponent::BeginPlay()
{
	Super::BeginPlay();
	DefaultArmLength = Boom->TargetArmLength;
	TargetArmLength = DefaultArmLength;
	DefaultFieldOfView = Camera->FieldOfView;
	TargetFieldOfView = DefaultFieldOfView;
	HeightNow = GetOwningSurvivor()->GetShoulderHeight();
	// The survivor moves first. The boom ticks after physics, so it comes after both.
	AddTickPrerequisiteActor(GetOwner());
}

void UEvacCameraRigComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Deactivate();
	Super::EndPlay(EndPlayReason);
}

void UEvacCameraRigComponent::Deactivate()
{
	if (IsActive())
	{
		ShowBodies();
	}
	Super::Deactivate();
}

AEvacSurvivorCharacter* UEvacCameraRigComponent::GetOwningSurvivor() const
{
	return CastChecked<AEvacSurvivorCharacter>(GetOwner());
}

void UEvacCameraRigComponent::TickComponent(const float DeltaTime, const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacCameraRigComponent::TickComponent);
	// How fast the camera eases into aiming and back; higher is faster.
	constexpr float AimEaseSpeed = 12.f;
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	Boom->TargetArmLength = FMath::FInterpTo(Boom->TargetArmLength, TargetArmLength, DeltaTime, AimEaseSpeed);
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, TargetFieldOfView, DeltaTime, AimEaseSpeed));
	UpdateShoulder(DeltaTime);
	UpdateHiddenBodies();
}

void UEvacCameraRigComponent::SetAimView(const UEvacWeaponDefinition* AimedWeapon)
{
	TargetArmLength = IsValid(AimedWeapon) ? AimedWeapon->AimArmLength : DefaultArmLength;
	TargetFieldOfView = IsValid(AimedWeapon) ? AimedWeapon->AimFieldOfView : DefaultFieldOfView;
}

void UEvacCameraRigComponent::ShiftHeight(const float By)
{
	// The boom moves with the capsule in this frame, and the next tick would come a frame too late.
	HeightNow += By;
	Boom->TargetOffset.Z += By;
}

float UEvacCameraRigComponent::FindClearShoulder(const FVector& From, const FVector& Out, const float Room, const float Now) const
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacCameraRigComponent::FindClearShoulder);
	// The path behind is measured with a probe this much wider than the boom's own, cm.
	constexpr float BoomGap = 2.f;
	// Moving the boom off the shoulder is worth it only if the path behind gets longer by this much, cm.
	constexpr float WorthIt = 30.f;
	const FVector Back = -Boom->GetTargetRotation().Vector();
	const float Length = Boom->TargetArmLength;
	const FCollisionShape Probe = FCollisionShape::MakeSphere(Boom->ProbeSize + BoomGap);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacShoulderBoom), /*bInTraceComplex=*/false, GetOwner());
	// Returns how far back the boom gets when it starts Shoulder cm out toward the shoulder, cm. Called only in this function, so
	// the references stay valid.
	const auto MeasureWayBack = [this, &From, &Out, &Back, Length, &Probe, &Params](float Shoulder) -> float
	{
		const FVector Start = From + Out * Shoulder;
		FHitResult Hit;
		const bool bHit = GetWorld()->SweepSingleByChannel(Hit, Start, Start + Back * Length, FQuat::Identity, Boom->ProbeChannel,
			Probe, Params);
		if (!bHit)
		{
			return Length;
		}
		return Hit.bStartPenetrating ? 0.f : static_cast<float>(Hit.Distance);
	};
	float Best = Room;
	float BestWay = MeasureWayBack(Room);
	// The boom's current start comes first, because no step is better than a small one.
	for (const float Shoulder : { FMath::Min(Now, Room), Room * 0.75f, Room * 0.5f, Room * 0.25f, 0.f })
	{
		if (BestWay > Length - WorthIt)
		{
			break;
		}
		const float Way = MeasureWayBack(Shoulder);
		if (Way > BestWay + WorthIt)
		{
			Best = Shoulder;
			BestWay = Way;
		}
	}
	return Best;
}

void UEvacCameraRigComponent::UpdateShoulder(const float DeltaSeconds)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacCameraRigComponent::UpdateShoulder);
	// How fast the boom's start follows a crouch and moves out to the shoulder; higher is faster.
	constexpr float HeightSpeed = 10.f;
	constexpr float ShoulderSpeed = 8.f;
	// The room is measured with a probe this much wider than the boom's own, cm. With an equal one the boom would start just
	// touching the wall, and its own sweep would hit in one frame and miss in the next.
	constexpr float WallGap = 4.f;
	const AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	HeightNow = FMath::FInterpTo(HeightNow, Survivor->GetShoulderHeight(), DeltaSeconds, HeightSpeed);
	const FVector Up(0.f, 0.f, HeightNow);
	const float Wanted = Survivor->GetShoulderFor(Survivor->GetLean());
	const float Side = Wanted < 0.f ? -1.f : 1.f;
	const FVector Right = FRotator(0.f, Survivor->GetControlRotation().Yaw, 0.f).RotateVector(FVector::RightVector);
	const FVector From = Boom->GetComponentLocation() + Up;
	const FCollisionShape Probe = FCollisionShape::MakeSphere(Boom->ProbeSize + WallGap);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacShoulderCamera), /*bInTraceComplex=*/false, Survivor);
	FHitResult Wall;
	float Room = FMath::Abs(Wanted);
	if (GetWorld()->SweepSingleByChannel(Wall, From, From + Right * Wanted, FQuat::Identity, Boom->ProbeChannel, Probe, Params))
	{
		Room = Wall.bStartPenetrating ? 0.f : Wall.Distance;
	}
	Room = FindClearShoulder(From, Right * Side, Room, FMath::Max(ShoulderNow * Side, 0.f));
	// The camera moves away from a wall at once. It moves back out, or over to the other shoulder, gradually.
	const bool bWallCameNearer = ShoulderNow * Side > Room;
	const bool bLeanEnds = FMath::Abs(Wanted) < FMath::Abs(ShoulderNow) && Room >= FMath::Abs(Wanted);
	const bool bAtOnce = bWallCameNearer && !bLeanEnds;
	ShoulderNow = bAtOnce ? Room * Side : FMath::FInterpTo(ShoulderNow, Room * Side, DeltaSeconds, ShoulderSpeed);
	Boom->TargetOffset = Up + Right * ShoulderNow;
}

void UEvacCameraRigComponent::UpdateHiddenBodies() const
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacCameraRigComponent::UpdateHiddenBodies);
	const UEvacCharacterSubsystem* Registry = UEvacCharacterSubsystem::Get(this);
	if (!IsValid(Registry))
	{
		return;
	}
	for (AEvacCharacter* Body : Registry->GetAll())
	{
		const float Limit = Body->IsHiddenFromCamera() ? CloseCameraShow : CloseCameraHide;
		Body->SetHiddenFromCamera(!Body->IsInVehicle() && GetDistanceToView(Body) < Limit);
	}
}

float UEvacCameraRigComponent::GetDistanceToView(const AEvacCharacter* Body) const
{
	// The ends of the body's center line, from the center of the capsule, cm. The distance to a line treats a camera over the
	// shoulder and one behind the back alike.
	constexpr float LineDown = 60.f;
	constexpr float LineUp = 70.f;
	// The point on the player's own survivor that has to stay in view, above the center of the capsule, cm.
	constexpr float ChestHeight = 40.f;
	if (!IsValid(Body))
	{
		return UE_BIG_NUMBER;
	}
	const FVector Low = Body->GetActorLocation() - FVector(0.f, 0.f, LineDown);
	const FVector High = Body->GetActorLocation() + FVector(0.f, 0.f, LineUp);
	const AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	if (Body == Survivor)
	{
		return FMath::PointDistToSegment(Camera->GetComponentLocation(), Low, High);
	}
	const APlayerController* Viewer = Cast<APlayerController>(Survivor->GetController());
	if (!IsValid(Viewer) || !IsValid(Viewer->PlayerCameraManager) || Survivor->IsInVehicle() || Body->IsDead())
	{
		return UE_BIG_NUMBER;
	}
	// Someone else is in the way when they stand inside the camera, or between it and the player's survivor, either along the
	// crosshair or along the line to the survivor.
	const FVector ViewPoint = Viewer->PlayerCameraManager->GetCameraLocation();
	const FVector Forward = Viewer->PlayerCameraManager->GetCameraRotation().Vector();
	const FVector ToSurvivor = Survivor->GetActorLocation() + FVector(0.f, 0.f, ChestHeight) - ViewPoint;
	const float Near = FMath::Max(static_cast<float>(ToSurvivor | Forward) - CloseCameraBeside, 0.f);
	float Distance = UE_BIG_NUMBER;
	for (const FVector& Along : { Forward, ToSurvivor.GetSafeNormal() })
	{
		FVector OnLine;
		FVector OnBody;
		FMath::SegmentDistToSegmentSafe(ViewPoint, ViewPoint + Along * Near, Low, High, OnLine, OnBody);
		Distance = FMath::Min(Distance, static_cast<float>(FVector::Dist(OnLine, OnBody)));
	}
	return Distance;
}

void UEvacCameraRigComponent::ShowBodies() const
{
	const UEvacCharacterSubsystem* Registry = UEvacCharacterSubsystem::Get(this);
	if (!IsValid(Registry))
	{
		return;
	}
	for (AEvacCharacter* Body : Registry->GetAll())
	{
		Body->SetHiddenFromCamera(false);
	}
}
