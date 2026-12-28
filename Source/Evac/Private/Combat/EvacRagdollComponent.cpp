#include "Combat/EvacRagdollComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/OverlapResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Evac.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "TimerManager.h"

namespace EvacRagdoll
{
	constexpr float CheckInterval = 0.2f;

	/** Time from the fall to the first check, s. */
	constexpr float FirstCheck = 0.6f;

	/** The body is laid down after this many still checks in a row. */
	constexpr int32 ChecksToLayDown = 2;

	const FName PelvisBone(TEXT("pelvis"));
	const FName HeadBone(TEXT("head"));
	const FName LeftThighBone(TEXT("thigh_l"));
	const FName RightThighBone(TEXT("thigh_r"));
	const FName CalfBone(TEXT("calf_r"));

	float GetYaw(const FVector& Direction)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
	}

	/** Returns the floor's Z in world space, or a little below the pelvis if no floor is found. */
	float FindFloorHeight(const UWorld* World, const AActor* Fallen, const FVector& Pelvis)
	{
		// The trace for the floor goes from this far above the pelvis to this far below it, cm.
		constexpr float LookFrom = 50.f;
		constexpr float LookDown = 300.f;
		// Approximate height of a lying pelvis above the floor, cm.
		constexpr float LyingHeight = 20.f;
		FHitResult Floor;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacRagdollFloor), /*bInTraceComplex=*/false, Fallen);
		const FVector From = Pelvis + FVector(0.f, 0.f, LookFrom);
		const FVector To = Pelvis - FVector(0.f, 0.f, LookDown);
		if (IsValid(World) && World->LineTraceSingleByObjectType(Floor, From, To, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			return Floor.ImpactPoint.Z;
		}
		return Pelvis.Z - LyingHeight;
	}

	/**
	 * Returns how far to move a body whose chest is under a vehicle to get it out, on the ground plane. Zero if there is no
	 * vehicle above the chest or every side is blocked by a wall. A chest under a chassis is out of reach: the vehicle cuts the
	 * ground around it out of the navmesh, and a hand from beside it falls short.
	 */
	FVector FindWayFromUnderVehicle(const UWorld* World, const AActor* Fallen, const FVector& Chest)
	{
		if (!IsValid(World))
		{
			return FVector::ZeroVector;
		}
		// Largest height of a vehicle's floor above the chest, cm.
		constexpr float LookUp = 150.f;
		// Half width of the column checked above the chest, cm: only what is right above it counts, not what is beside it.
		constexpr float ColumnHalfWidth = 5.f;
		// The chest ends up this far beyond the vehicle's side, within reach from the walkable ground there, cm.
		constexpr float Clear = 40.f;
		constexpr int32 NumSides = 4;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacRagdollUnderVehicle), /*bInTraceComplex=*/false, Fallen);
		TArray<FOverlapResult> Over;
		const FCollisionShape Column = FCollisionShape::MakeBox(FVector(ColumnHalfWidth, ColumnHalfWidth, LookUp * 0.5f));
		World->OverlapMultiByObjectType(Over, Chest + FVector(0.f, 0.f, LookUp * 0.5f), FQuat::Identity,
			FCollisionObjectQueryParams(ECC_Vehicle), Column, Params);
		for (const FOverlapResult& Each : Over)
		{
			const UPrimitiveComponent* Vehicle = Each.GetComponent();
			if (!IsValid(Vehicle))
			{
				continue;
			}
			const FTransform Frame = Vehicle->GetComponentTransform();
			const FBox Box = Vehicle->CalcBounds(FTransform::Identity).GetBox();
			const FVector At = Frame.InverseTransformPositionNoScale(Chest);
			// The four sides of the vehicle, the nearest first.
			struct FSide
			{
				double Distance = 0.0;
				FVector Direction = FVector::ZeroVector;
			};
			TArray<FSide, TInlineAllocator<NumSides>> Sides = {
				{ At.Y - Box.Min.Y, FVector(0.f, -1.f, 0.f) },
				{ Box.Max.Y - At.Y, FVector(0.f, 1.f, 0.f) },
				{ At.X - Box.Min.X, FVector(-1.f, 0.f, 0.f) },
				{ Box.Max.X - At.X, FVector(1.f, 0.f, 0.f) },
			};
			Sides.Sort([](const FSide& A, const FSide& B)
			{
				return A.Distance < B.Distance;
			});
			for (const FSide& Side : Sides)
			{
				FVector Shift = Frame.TransformVectorNoScale(Side.Direction) * (FMath::Max(Side.Distance, 0.0) + Clear);
				Shift.Z = 0.f;
				// Do not push the body into a wall beside the vehicle, such as in the garage.
				FHitResult Wall;
				if (!World->LineTraceSingleByObjectType(Wall, Chest, Chest + Shift, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
				{
					return Shift;
				}
			}
		}
		return FVector::ZeroVector;
	}

	void SetLyingCollision(USkeletalMeshComponent* Body, const ECollisionEnabled::Type Enabled)
	{
		if (!IsValid(Body))
		{
			return;
		}
		Body->SetCollisionProfileName(TEXT("Ragdoll"));
		// Survivors walk over the body, vehicles drive over it and the camera ignores it. Melee hits do not look for physics bodies, and
		// FEvacShotTrace lets shots pass through a body on the ground.
		Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Body->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
		// Vehicle wheels trace for the ground on this channel: a body that responded to it would stop the vehicle.
		Body->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore);
		Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Body->SetCollisionEnabled(Enabled);
	}

	/**
	 * Returns where the capsule goes: ActorLocation, or on the floor beside the vehicle that the body came to rest under (see
	 * FindWayFromUnderVehicle). The pose is relative to the capsule, so the whole body moves with it.
	 */
	FVector GetRestLocation(const UWorld* World, const AActor* Fallen, const FVector& Chest, const FVector& Pelvis,
		const FVector& ActorLocation, const float HalfHeight)
	{
		const FVector OutFromUnder = FindWayFromUnderVehicle(World, Fallen, Chest);
		if (OutFromUnder.IsNearlyZero())
		{
			return ActorLocation;
		}
		const float FloorThere = FindFloorHeight(World, Fallen, Pelvis + OutFromUnder);
		UE_LOG(LogEvac, Log, TEXT("%s: the body came to rest under a vehicle, laid down %.0f cm aside"), *GetNameSafe(Fallen),
			OutFromUnder.Size());
		return FVector(ActorLocation.X + OutFromUnder.X, ActorLocation.Y + OutFromUnder.Y, FloorThere + HalfHeight);
	}

	/**
	 * Returns the local bone transforms of the body as it lies now, for a component that will be at NewComponent. The root bone
	 * absorbs the difference.
	 */
	TArray<FTransform> TakePose(USkeletalMeshComponent* Body, const FTransform& NewComponent)
	{
		FPoseSnapshot Snapshot;
		if (!IsValid(Body))
		{
			return Snapshot.LocalTransforms;
		}
		Body->SnapshotPose(Snapshot);
		if (Snapshot.LocalTransforms.Num() > 0)
		{
			Snapshot.LocalTransforms[0] = (Snapshot.LocalTransforms[0] * Body->GetComponentTransform()).GetRelativeTransform(NewComponent);
		}
		return Snapshot.LocalTransforms;
	}
}

UEvacRagdollComponent::UEvacRagdollComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UEvacRagdollComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UEvacRagdollComponent, Rest);
}

void UEvacRagdollComponent::BeginPlay()
{
	Super::BeginPlay();
	if (bShowingRestPose)
	{
		// For a player who joins while the body lies, it was laid down before anyone could subscribe.
		OnLaidDown.Broadcast();
	}
}

void UEvacRagdollComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SettleTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

AEvacCharacter* UEvacRagdollComponent::GetCharacter() const
{
	return CastChecked<AEvacCharacter>(GetOwner());
}

USkeletalMeshComponent* UEvacRagdollComponent::GetBody() const
{
	return GetCharacter()->GetMesh();
}

const FEvacGetUp* UEvacRagdollComponent::FindGetUp(const bool bFaceUp) const
{
	const UEvacSurvivorDefinition* Survivor = GetCharacter()->GetSurvivor();
	if (!IsValid(Survivor))
	{
		return nullptr;
	}
	const FEvacGetUp& GetUp = bFaceUp ? Survivor->GetUpFromBack : Survivor->GetUpFromFront;
	return IsValid(GetUp.Montage) ? &GetUp : nullptr;
}

bool UEvacRagdollComponent::StartRagdoll(const bool bLayDown)
{
	USkeletalMeshComponent* Body = GetBody();
	if (!IsValid(Body->GetPhysicsAsset()))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: the body has no physics asset (mesh %s), it cannot fall as a ragdoll"), *GetNameSafe(GetOwner()),
			*GetNameSafe(Body->GetSkeletalMeshAsset()));
		return false;
	}
	if (bRagdolling || bShowingRestPose)
	{
		return true;
	}
	// The body may fall again while it is getting up. Left playing, that montage would end during the next get-up and finish it early.
	const FEvacGetUp* LastGetUp = FindGetUp(Rest.bFaceUp);
	if (UAnimInstance* Animation = Body->GetAnimInstance(); IsValid(Animation) && LastGetUp != nullptr)
	{
		Animation->Montage_Stop(/*InBlendOutTime=*/0.f, LastGetUp->Montage);
	}
	// The body keeps the character's velocity, whether from running or from a blast.
	const FVector Velocity = GetOwner()->GetVelocity();
	bRagdolling = true;
	SetPhysics(true);
	Body->SetAllPhysicsLinearVelocity(Velocity);

	// A client waits for the server to lay the body down.
	if (bLayDown && !GetOwner()->HasAuthority())
	{
		return true;
	}
	RagdollStartTime = GetWorld()->GetTimeSeconds();
	StillChecks = 0;
	GetWorld()->GetTimerManager().SetTimer(SettleTimerHandle, this,
		bLayDown ? &UEvacRagdollComponent::CheckSettled : &UEvacRagdollComponent::CheckStill,
		EvacRagdoll::CheckInterval, /*InbLoop=*/true, EvacRagdoll::FirstCheck);
	return true;
}

void UEvacRagdollComponent::SetPhysics(const bool bOn)
{
	USkeletalMeshComponent* Body = GetBody();
	AEvacCharacter* Character = GetCharacter();
	if (bOn)
	{
		EvacRagdoll::SetLyingCollision(Body, ECollisionEnabled::QueryAndPhysics);
		Body->SetAllBodiesSimulatePhysics(true);
		Body->SetSimulatePhysics(true);
		Body->WakeAllRigidBodies();
		return;
	}

	Body->SetSimulatePhysics(false);
	Body->SetAllBodiesSimulatePhysics(false);
	Body->bBlendPhysics = false;
	// Restore the class defaults. The settings from just before the fall could be from the middle of a hit push.
	Character->ResetBodyCollision();
	// Physics may have moved the component away from the capsule, so put it back in its place under it.
	const FTransform Relative = GetDefault<AEvacCharacter>(Character->GetClass())->GetMesh()->GetRelativeTransform();
	if (Body->GetAttachParent() != Character->GetCapsuleComponent())
	{
		Body->AttachToComponent(Character->GetCapsuleComponent(), FAttachmentTransformRules::KeepWorldTransform);
	}
	Body->SetRelativeTransform(Relative, /*bSweep=*/false, /*OutSweepHitResult=*/nullptr, ETeleportType::TeleportPhysics);
}

void UEvacRagdollComponent::CheckSettled()
{
	const USkeletalMeshComponent* Body = GetBody();
	if (!bRagdolling)
	{
		GetWorld()->GetTimerManager().ClearTimer(SettleTimerHandle);
		return;
	}
	const float Speed = Body->GetPhysicsLinearVelocity(EvacRagdoll::PelvisBone).Size();
	StillChecks = Speed < SettleSpeed ? StillChecks + 1 : 0;
	const bool bOutOfTime = GetWorld()->GetTimeSeconds() - RagdollStartTime > MaxSettleTime;
	if (StillChecks >= EvacRagdoll::ChecksToLayDown || bOutOfTime)
	{
		GetWorld()->GetTimerManager().ClearTimer(SettleTimerHandle);
		LayDown();
	}
}

void UEvacRagdollComponent::CheckStill()
{
	USkeletalMeshComponent* Body = GetBody();
	if (!bRagdolling)
	{
		GetWorld()->GetTimerManager().ClearTimer(SettleTimerHandle);
		return;
	}
	// A resting body rarely falls asleep on its own: its joints keep pulling it a little, and on a slope that looks like
	// crawling. Below this speed it counts as resting, cm/s.
	constexpr float Creep = 12.f;
	constexpr int32 ChecksToFreeze = 5;
	// A body that something keeps moving is frozen anyway after this long, s, or it would cost physics for the rest of the match.
	constexpr double LongestMotion = 10.0;
	// Measured by how far the bones moved since the last check. Their physics velocity is useless here: it stays at up to 65 cm/s
	// forever for a head that the neck presses to the ground, even though the head lies still.
	const FName Bones[] = { EvacRagdoll::PelvisBone, EvacRagdoll::HeadBone, EvacRagdoll::CalfBone };
	LastBonePlaces.SetNumZeroed(UE_ARRAY_COUNT(Bones));
	double Farthest = 0.0;
	for (int32 Index = 0; Index < LastBonePlaces.Num(); ++Index)
	{
		const FVector Place = Body->GetBoneLocation(Bones[Index]);
		Farthest = FMath::Max(Farthest, FVector::Dist(Place, LastBonePlaces[Index]));
		LastBonePlaces[Index] = Place;
	}
	StillChecks = Farthest < Creep * EvacRagdoll::CheckInterval ? StillChecks + 1 : 0;
	const bool bOutOfTime = GetWorld()->GetTimeSeconds() - RagdollStartTime > LongestMotion;
	if (StillChecks >= ChecksToFreeze || !Body->IsAnyRigidBodyAwake() || bOutOfTime)
	{
		GetWorld()->GetTimerManager().ClearTimer(SettleTimerHandle);
		Freeze();
	}
}

void UEvacRagdollComponent::Freeze()
{
	const AEvacCharacter* Character = GetCharacter();
	USkeletalMeshComponent* Body = GetBody();
	if (!IsValid(Body->GetSkeletalMeshAsset()))
	{
		return;
	}
	// The capsule stays where the enemy died: its location comes from the server, while the pose is each machine's own.
	const FTransform MeshRelative = GetDefault<AEvacCharacter>(Character->GetClass())->GetMesh()->GetRelativeTransform();
	const TArray<FTransform> Pose = EvacRagdoll::TakePose(Body, MeshRelative * Character->GetActorTransform());
	ShowRestPose(Pose);
	EvacRagdoll::SetLyingCollision(Body, ECollisionEnabled::QueryOnly);
	RefreshPose();
	// Stop updating the animation and the bones. The visible mesh takes the pose from here.
	Body->bNoSkeletonUpdate = true;
	OnFrozen.Broadcast();
}

void UEvacRagdollComponent::LayDown()
{
	AEvacCharacter* Character = GetCharacter();
	USkeletalMeshComponent* Body = GetBody();
	if (!IsValid(Body->GetSkeletalMeshAsset()))
	{
		return;
	}

	// Find which side is up: the hip line, left to right, crossed with the line up the body gives the direction the chest faces.
	const FVector PelvisAt = Body->GetBoneLocation(EvacRagdoll::PelvisBone);
	const FVector HeadAt = Body->GetBoneLocation(EvacRagdoll::HeadBone);
	const FVector Right = Body->GetBoneLocation(EvacRagdoll::RightThighBone) - Body->GetBoneLocation(EvacRagdoll::LeftThighBone);
	const FVector Chest = FVector::CrossProduct(Right, HeadAt - PelvisAt);
	const bool bFaceUp = Chest.Z >= 0.f;
	const float BodyYawWorld = EvacRagdoll::GetYaw(HeadAt - PelvisAt);
	const float FloorZ = EvacRagdoll::FindFloorHeight(GetWorld(), Character, PelvisAt);

	// The capsule goes under the body, rotated so that the get-up for this side starts where the body lies: its pelvis over the
	// body's pelvis and its line along the body's. Without a get-up, the capsule only moves under the pelvis.
	const FEvacGetUp* GetUp = FindGetUp(bFaceUp);
	const FTransform MeshRelative = GetDefault<AEvacCharacter>(Character->GetClass())->GetMesh()->GetRelativeTransform();
	const float MeshYaw = MeshRelative.Rotator().Yaw;
	float ActorYaw = Character->GetActorRotation().Yaw;
	FVector2D PelvisInMesh = FVector2D::ZeroVector;
	if (GetUp != nullptr)
	{
		ActorYaw = BodyYawWorld - GetUp->BodyYaw - MeshYaw;
		PelvisInMesh = GetUp->Pelvis;
	}
	const FRotator MeshWorldRotation(0.f, ActorYaw + MeshYaw, 0.f);
	const FVector PelvisOffset = MeshWorldRotation.RotateVector(FVector(PelvisInMesh.X, PelvisInMesh.Y, 0.f));
	const float HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector ActorLocation(PelvisAt.X - PelvisOffset.X, PelvisAt.Y - PelvisOffset.Y, FloorZ + HalfHeight);

	// Relative to where the component will be once the capsule has moved.
	TArray<FTransform> Pose = EvacRagdoll::TakePose(Body, MeshRelative * FTransform(FRotator(0.f, ActorYaw, 0.f), ActorLocation));

	const FVector RestLocation = EvacRagdoll::GetRestLocation(GetWorld(), Character, Body->GetBoneLocation(ChestBone), PelvisAt,
		ActorLocation, HalfHeight);

	// 0 means no rest, so skip it when the number wraps around.
	constexpr uint8 LastSerial = TNumericLimits<uint8>::Max();
	Rest.Serial = Rest.Serial == LastSerial ? 1 : Rest.Serial + 1;
	Rest.bFaceUp = bFaceUp;
	Rest.ActorLocation = RestLocation;
	Rest.ActorYaw = ActorYaw;
	Rest.LocalTransforms = MoveTemp(Pose);
	ApplyRest();
	GetOwner()->ForceNetUpdate();
}

void UEvacRagdollComponent::OnRep_Rest()
{
	ApplyRest();
}

void UEvacRagdollComponent::ApplyRest()
{
	AEvacCharacter* Character = GetCharacter();
	if (Rest.Serial == 0 || Rest.Serial == AppliedSerial || !Character->IsDead())
	{
		return;
	}
	const USkeletalMesh* Mesh = GetBody()->GetSkeletalMeshAsset();
	if (!IsValid(Mesh) || Mesh->GetRefSkeleton().GetNum() != Rest.LocalTransforms.Num())
	{
		return;
	}
	AppliedSerial = Rest.Serial;

	// The same pose on every machine, with the capsule under the body. Each machine moves its own copy, because the owner's
	// client accepts no moves from the server while the body is down.
	ShowRestPose(Rest.LocalTransforms);
	if (Character->GetLocalRole() == ROLE_AutonomousProxy)
	{
		// The owner's client may still hold an unsent move. Combined with the next one, it would turn the capsule, and the body
		// with it, back to where it started, so send it now.
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			Movement->FlushServerMoves();
		}
	}
	Character->SetActorLocationAndRotation(Rest.ActorLocation, FRotator(0.f, Rest.ActorYaw, 0.f), /*bSweep=*/false,
		/*OutSweepHitResult=*/nullptr, ETeleportType::TeleportPhysics);
	RefreshPose();
	OnLaidDown.Broadcast();
}

void UEvacRagdollComponent::RefreshPose() const
{
	// Refresh the body first: a model with different proportions takes its pose from it. A mesh that just follows the bones has
	// no animation of its own.
	for (USkeletalMeshComponent* Each : { GetBody(), GetCharacter()->GetVisibleMesh() })
	{
		if (IsValid(Each->GetAnimInstance()))
		{
			Each->TickAnimation(0.f, /*bNeedsValidRootMotion=*/false);
			Each->RefreshBoneTransforms();
		}
	}
}

void UEvacRagdollComponent::ShowRestPose(const TArray<FTransform>& LocalTransforms)
{
	const USkeletalMesh* Mesh = GetBody()->GetSkeletalMeshAsset();
	if (!IsValid(Mesh))
	{
		return;
	}
	RestPose.LocalTransforms = LocalTransforms;
	RestPose.BoneNames.Reset(LocalTransforms.Num());
	for (int32 Index = 0; Index < LocalTransforms.Num(); ++Index)
	{
		RestPose.BoneNames.Add(Mesh->GetRefSkeleton().GetBoneName(Index));
	}
	RestPose.SkeletalMeshName = Mesh->GetFName();
	RestPose.bIsValid = true;
	++RestPoseVersion;
	bShowingRestPose = true;
	bRagdolling = false;
	SetPhysics(false);
}

FTransform UEvacRagdollComponent::GetRestComponentTransform(const int32 BoneIndex) const
{
	const USkeletalMesh* Mesh = GetBody()->GetSkeletalMeshAsset();
	if (!IsValid(Mesh) || !RestPose.LocalTransforms.IsValidIndex(BoneIndex))
	{
		return FTransform::Identity;
	}
	FTransform Result = RestPose.LocalTransforms[BoneIndex];
	for (int32 Parent = Mesh->GetRefSkeleton().GetParentIndex(BoneIndex); Parent != INDEX_NONE;
		Parent = Mesh->GetRefSkeleton().GetParentIndex(Parent))
	{
		Result = Result * RestPose.LocalTransforms[Parent];
	}
	return Result;
}

bool UEvacRagdollComponent::TryGetChest(FVector& OutLocation, float& OutAcrossYaw) const
{
	const USkeletalMeshComponent* Body = GetBody();
	const USkeletalMesh* Mesh = Body->GetSkeletalMeshAsset();
	if (!bShowingRestPose || !IsValid(Mesh))
	{
		return false;
	}
	const int32 ChestIndex = Mesh->GetRefSkeleton().FindBoneIndex(ChestBone);
	const int32 PelvisIndex = Mesh->GetRefSkeleton().FindBoneIndex(EvacRagdoll::PelvisBone);
	const int32 HeadIndex = Mesh->GetRefSkeleton().FindBoneIndex(EvacRagdoll::HeadBone);
	if (ChestIndex == INDEX_NONE || PelvisIndex == INDEX_NONE || HeadIndex == INDEX_NONE)
	{
		return false;
	}
	// The body's component is at its class default place under the capsule, which the rest pose is relative to.
	const FTransform Component = Body->GetComponentTransform();
	OutLocation = Component.TransformPosition(GetRestComponentTransform(ChestIndex).GetLocation());
	const FVector HeadInRest = GetRestComponentTransform(HeadIndex).GetLocation();
	const FVector PelvisInRest = GetRestComponentTransform(PelvisIndex).GetLocation();
	// Perpendicular to the line up the body.
	OutAcrossYaw = EvacRagdoll::GetYaw(Component.TransformVector(HeadInRest - PelvisInRest)) + 90.f;
	return true;
}

UAnimMontage* UEvacRagdollComponent::StopRagdoll(const bool bGetUp)
{
	const AEvacCharacter* Character = GetCharacter();
	GetWorld()->GetTimerManager().ClearTimer(SettleTimerHandle);
	const bool bWasLaidDown = bShowingRestPose;
	if (bRagdolling)
	{
		bRagdolling = false;
		SetPhysics(false);
	}
	bShowingRestPose = false;
	if (Character->HasAuthority())
	{
		// A new fall must not pick up an old rest.
		Rest.LocalTransforms.Reset();
	}

	const FEvacGetUp* GetUp = FindGetUp(Rest.bFaceUp);
	UAnimInstance* Animation = GetBody()->GetAnimInstance();
	if (!bGetUp || !bWasLaidDown || GetUp == nullptr || !IsValid(Animation))
	{
		return nullptr;
	}
	Animation->Montage_Play(GetUp->Montage);
	return GetUp->Montage;
}
