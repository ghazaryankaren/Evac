#include "Animation/EvacBodyAnimGatherer.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/PoseSnapshot.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacRagdollComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "EvacGameplayTags.h"
#include "GameFramework/Character.h"
#include "Vehicle/EvacGasCan.h"
#include "Vehicle/EvacGasCanDefinition.h"
#include "Vehicle/EvacVehicle.h"
#include "Vehicle/EvacVehicleDefinition.h"
#include "Vehicle/EvacVehicleMovementComponent.h"
#include "World/EvacPushable.h"

namespace EvacBodyBones
{
	const FName Neck(TEXT("neck_01"));
	const FName Pelvis(TEXT("pelvis"));
	const FName RightHand(TEXT("hand_r"));
}

namespace EvacBodyHand
{
	/**
	 * Directions of the fingers and the palm of the body's right hand in the local space of hand_r, measured on the skeleton. For
	 * the left hand both are negated.
	 */
	const FVector Fingers(-0.996, -0.088, 0.020);
	const FVector Palm(-0.083, 0.982, 0.169);

	/** The result is in the space of the given directions. */
	FRotator GetTurnToward(const FVector& ToFingers, const FVector& ToPalm, const bool bRight)
	{
		const double Side = bRight ? 1.0 : -1.0;
		const FQuat Wanted = FRotationMatrix::MakeFromXZ(ToFingers, ToPalm).ToQuat();
		const FQuat Own = FRotationMatrix::MakeFromXZ(Fingers * Side, Palm * Side).ToQuat();
		return (Wanted * Own.Inverse()).Rotator();
	}
}

namespace EvacGunUp
{
	// Pose of a gun raised at a wall, in the body's component space: forward is +Y, the body's right is -X.

	const FVector Barrel(0.22, 0.30, 0.93);

	/** Direction of the gun's top: the sights face the character. */
	const FVector Top(0.10, -0.95, 0.28);

	/** Position of the right hand relative to the neck. */
	const FVector HandFromNeck(-15.0, 25.0, -33.0);

	/** How fast the gun is raised and lowered, in full moves per second. */
	constexpr float UpSpeed = 6.f;
	constexpr float DownSpeed = 4.5f;
}

void FEvacBodyAnimGatherer::SetInstance(UAnimInstance* InInstance)
{
	Instance = InInstance;
	Character = IsValid(InInstance) ? Cast<ACharacter>(InInstance->TryGetPawnOwner()) : nullptr;
	Movement = IsValid(Character) ? Cast<UEvacMovementComponent>(Character->GetCharacterMovement()) : nullptr;
	Inputs = FEvacAnimInputs();
}

FEvacBodyAnimGatherer::FHandShare FEvacBodyAnimGatherer::ShareHand(const float GunUpAlpha, const float PushAlpha)
{
	// The object takes the hand over from the gun, so the IK never lets go of it on the way.
	const float Alpha = PushAlpha + GunUpAlpha * (1.f - PushAlpha);
	return { .Alpha = Alpha, .ToObject = Alpha > 0.f ? PushAlpha / Alpha : 0.f };
}

void FEvacBodyAnimGatherer::Gather(const float InDeltaSeconds, FPoseSnapshot& OutRestPose)
{
	if (!IsValid(Instance) || !IsValid(Character) || !IsValid(Movement))
	{
		Inputs.bValid = false;
		return;
	}

	const AEvacCharacter* Own = Cast<AEvacCharacter>(Character);
	// Only survivors carry and push objects.
	const AEvacSurvivorCharacter* Survivor = Cast<AEvacSurvivorCharacter>(Character);
	const AEvacGasCan* GasCan = IsValid(Survivor) ? Survivor->GetCarriedGasCan() : nullptr;
	const AEvacPushable* Pushed = IsValid(Survivor) ? Survivor->GetPushed() : nullptr;
	const UAbilitySystemComponent* Abilities = IsValid(Own) ? Own->GetAbilitySystemComponent() : nullptr;
	const UAnimMontage* AbilityMontage = IsValid(Abilities) ? Abilities->GetCurrentMontage() : nullptr;
	GatherMovement();
	GatherSeat(Own);
	GatherStance(Own, GasCan, Pushed);
	GatherRestPose(Own, OutRestPose);
	GatherPour(Own, GasCan, AbilityMontage);
	GatherPushHands(Pushed, AbilityMontage, InDeltaSeconds);
	GatherWeapon(Own, InDeltaSeconds);
	const bool bFacesThing = IsValid(Own) && IsValid(Abilities) && Movement->HasFacingOverride();
	// The hands are working on an object the body is facing, while the camera may look elsewhere. If the upper body followed the
	// camera, it would pull the hands off the object.
	const bool bWorksOnThing = bFacesThing && Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Interacting);
	// Shares of the whole way per second.
	constexpr float AimShareSpeed = 3.5f;
	AimShareNow = FMath::FInterpConstantTo(AimShareNow, bWorksOnThing ? 0.f : 1.f, InDeltaSeconds, AimShareSpeed);
	Inputs.AimShare = AimShareNow;
	const bool bThrowsAtTarget = bFacesThing && Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Throwing);
	if (bThrowsAtTarget)
	{
		// The body faces the target of the throw while the camera may look elsewhere, so the chest stays with the body.
		Inputs.AimRotation = FRotator(0.f, Inputs.Rotation.Yaw, 0.f);
		Inputs.bAimAtPoint = false;
	}
	Inputs.bValid = true;
}

void FEvacBodyAnimGatherer::GatherMovement()
{
	Inputs.Location = Character->GetActorLocation();
	Inputs.Rotation = Character->GetActorRotation();
	Inputs.AimRotation = Character->GetBaseAimRotation();
	Inputs.Velocity = Character->GetVelocity();
	Inputs.Acceleration = Movement->GetCurrentAcceleration();
	Inputs.MaxAcceleration = Movement->GetMaxAcceleration();
	Inputs.IntendedSpeed = Movement->GetMaxSpeed() * Movement->GetAnalogInputModifier();
	Inputs.GravityZ = Movement->GetGravityZ();
	Inputs.GroundDistance = Movement->GetGroundDistance();
	Inputs.RunSpeed = Movement->MaxWalkSpeed;
	Inputs.GroundFriction = Movement->GroundFriction;
	Inputs.BrakingFriction = Movement->BrakingFriction;
	Inputs.BrakingFrictionFactor = Movement->BrakingFrictionFactor;
	Inputs.BrakingDecelerationWalking = Movement->BrakingDecelerationWalking;
	Inputs.bUseSeparateBrakingFriction = Movement->bUseSeparateBrakingFriction;
	Inputs.bIsMovingOnGround = Movement->IsMovingOnGround();
	Inputs.bIsFalling = Movement->IsFalling();
	Inputs.bInWalkZone = Movement->IsInWalkZone();
}

void FEvacBodyAnimGatherer::GatherSeat(const AEvacCharacter* Own)
{
	Inputs.SeatPose = 0;
	Inputs.Steering = 0.f;
	Inputs.bHandsOnRim = false;
	const AEvacVehicle* Vehicle = IsValid(Own) ? Cast<AEvacVehicle>(Own->GetCurrentVehicle()) : nullptr;
	if (!IsValid(Vehicle))
	{
		return;
	}
	const bool bDriver = Vehicle->GetDriver() == Own;
	Inputs.SeatPose = bDriver ? 1 : 2;
	if (!bDriver)
	{
		return;
	}
	// Use the steering applied to the wheels, which is the same on every machine.
	const UEvacVehicleMovementComponent* VehicleMovement = Vehicle->GetEvacMovement();
	Inputs.Steering = IsValid(VehicleMovement) ? VehicleMovement->GetAppliedSteering() : 0.f;
	const UEvacVehicleDefinition* Definition = Vehicle->GetDefinition();
	if (!IsValid(Definition))
	{
		return;
	}
	const float Turn = FMath::Clamp(Inputs.Steering, -1.f, 1.f) * Definition->GripTurnAtFullSteering;
	FVector Right;
	FVector Left;
	// A seated montage, such as turning the ignition key, takes the hands off the rim.
	if (!Instance->IsAnyMontagePlaying()
		&& Definition->TryGetWristOnRim(Definition->RightGripAngle + Turn, Right)
		&& Definition->TryGetWristOnRim(Definition->LeftGripAngle + Turn, Left))
	{
		const FTransform VehicleSpace = Vehicle->GetActorTransform();
		const FTransform Component = Instance->GetSkelMeshComponent()->GetComponentTransform();
		Inputs.SteerRightHand = Component.InverseTransformPosition(VehicleSpace.TransformPosition(Right));
		Inputs.SteerLeftHand = Component.InverseTransformPosition(VehicleSpace.TransformPosition(Left));
		Inputs.bHandsOnRim = true;
	}
}

void FEvacBodyAnimGatherer::GatherStance(const AEvacCharacter* Own, const AEvacGasCan* GasCan, const AEvacPushable* Pushed)
{
	// Pushing an object faster than this makes the legs walk, cm/s.
	constexpr float LeastPushSpeed = 20.f;
	const bool bCharacter = IsValid(Own);
	// A pouring can is still in the hand, so the carrying pose stays on under the pouring IK.
	Inputs.bCarryingGasCan = IsValid(GasCan)
		&& (GasCan->GetState() == EEvacGasCanState::Carried || GasCan->GetState() == EEvacGasCanState::Pouring);
	Inputs.bAiming = bCharacter && Own->IsAimingDownSights();
	Inputs.bCrouched = bCharacter && Own->bIsCrouched;
	const bool bOnFoot = bCharacter && Inputs.SeatPose == 0;
	Inputs.Lean = bOnFoot ? Own->GetLean() : 0;
	if (IsValid(Pushed) && Inputs.Velocity.SizeSquared2D() > FMath::Square(LeastPushSpeed))
	{
		// The body is not moved by input here, but for the legs this is a walk at that speed.
		Inputs.Acceleration = Inputs.Velocity.GetSafeNormal2D() * Inputs.MaxAcceleration;
		Inputs.IntendedSpeed = Inputs.Velocity.Size2D();
	}
	// The body faces +Y in component space.
	const USkeletalMeshComponent* Body = Instance->GetSkelMeshComponent();
	const FVector Torso = Body->GetSocketTransform(EvacBodyBones::Neck, RTS_Component).GetLocation()
		- Body->GetSocketTransform(EvacBodyBones::Pelvis, RTS_Component).GetLocation();
	Inputs.Stoop = FMath::RadiansToDegrees(FMath::Atan2(Torso.Y, FMath::Max(1.0, Torso.Z)));
	Inputs.bDown = bCharacter && Own->IsDead();
	Inputs.bGettingUp = bCharacter && Own->IsGettingUp();
	if (Inputs.bDown || Inputs.bGettingUp)
	{
		// Movement is disabled while the body is lying down or getting up. Without this, the state machine under the montage
		// would keep the state from the moment of the fall, and a character who fell while running would come out of the get-up
		// running.
		Inputs.bIsMovingOnGround = true;
		Inputs.bIsFalling = false;
		Inputs.Velocity = FVector::ZeroVector;
		Inputs.Acceleration = FVector::ZeroVector;
	}
}

void FEvacBodyAnimGatherer::GatherRestPose(const AEvacCharacter* InOwn, FPoseSnapshot& OutRestPose)
{
	Inputs.bShowRestPose = false;
	if (const UEvacRagdollComponent* Ragdoll = IsValid(InOwn) ? InOwn->GetRagdoll() : nullptr)
	{
		Inputs.bShowRestPose = Ragdoll->IsShowingRestPose();
		if (Ragdoll->GetRestPoseVersion() != RestPoseVersion)
		{
			RestPoseVersion = Ragdoll->GetRestPoseVersion();
			OutRestPose = Ragdoll->GetRestPose();
		}
	}
}

void FEvacBodyAnimGatherer::GatherPour(const AEvacCharacter* Own, const AEvacGasCan* GasCan, const UAnimMontage* Playing)
{
	Inputs.RightHandIKAlpha = 0.f;
	Inputs.LeftHandIKAlpha = 0.f;
	Inputs.HandsLean = 0.f;
	Inputs.PushHandsAlpha = 0.f;
	// A pouring montage of the ability system moves the arms by itself. Hit reactions do not count: they play directly on the
	// body.
	const bool bPoursByIK = IsValid(GasCan) && GasCan->GetCarrier() == Own && !IsValid(Playing);
	FTransform PourHand;
	FVector PourLeft;
	float LeftHand = 0.f;
	PourNow = 0.f;
	if (bPoursByIK && GasCan->TryGetPourPose(PourNow, PourHand, LeftHand, PourLeft))
	{
		const FTransform Component = Instance->GetSkelMeshComponent()->GetComponentTransform();
		const FTransform HandInComponent = PourHand.GetRelativeTransform(Component);
		Inputs.RightHandIKLocation = HandInComponent.GetLocation();
		Inputs.RightHandIKRotation = HandInComponent.Rotator();
		Inputs.RightHandIKAlpha = PourNow;
		Inputs.LeftHandIKLocation = Component.InverseTransformPosition(PourLeft);
		Inputs.LeftHandIKAlpha = LeftHand;
		Inputs.HandsLean = GasCan->GetDefinition()->PourLean * PourNow;
	}
}

void FEvacBodyAnimGatherer::GatherPushHands(const AEvacPushable* Pushed, const UAnimMontage* Playing, const float DeltaSeconds)
{
	// How fast the hands move onto the object and off it, in full moves per second.
	constexpr float HandsSpeed = 3.5f;
	FEvacPushHands Push;
	const bool bHandsOnThing = IsValid(Pushed) && Pushed->TryGetHands(Playing, Push);
	PushHandsNow = FMath::FInterpConstantTo(PushHandsNow, bHandsOnThing ? 1.f : 0.f, DeltaSeconds, HandsSpeed);
	if (bHandsOnThing)
	{
		const FTransform Component = Instance->GetSkelMeshComponent()->GetComponentTransform();
		PushRightHand = Component.InverseTransformPosition(Push.Right);
		PushLeftHand = Component.InverseTransformPosition(Push.Left);
		// Take the hand rotation from the object, not from the pose: a rotation read from the last frame would freeze as the arms
		// come up.
		const FVector Fingers = Component.InverseTransformVectorNoScale(Push.Fingers);
		const FVector Palm = Component.InverseTransformVectorNoScale(Push.Palm);
		PushRightTurn = EvacBodyHand::GetTurnToward(Fingers, Palm, /*bRight=*/true);
		PushLeftTurn = EvacBodyHand::GetTurnToward(Fingers, Palm, /*bRight=*/false);
		PushLean = Push.Lean;
	}
	// The pouring hands use the same IK and have priority.
	if (PushHandsNow > 0.f && PourNow <= 0.f)
	{
		Inputs.RightHandIKAlpha = PushHandsNow;
		Inputs.LeftHandIKAlpha = PushHandsNow;
		Inputs.RightHandIKLocation = PushRightHand;
		Inputs.LeftHandIKLocation = PushLeftHand;
		Inputs.RightHandIKRotation = PushRightTurn;
		Inputs.PushHandsAlpha = PushHandsNow;
		Inputs.PushLeftHandRotation = PushLeftTurn;
		Inputs.HandsLean = PushLean * PushHandsNow;
	}
}

void FEvacBodyAnimGatherer::GatherWeapon(const AEvacCharacter* Own, const float DeltaSeconds)
{
	static const FName MuzzleSocket(TEXT("Muzzle"));
	const UEvacEquipmentComponent* Equipment = IsValid(Own) ? Own->GetEquipment() : nullptr;
	const UEvacWeaponDefinition* InHand = IsValid(Equipment) ? Equipment->GetActiveWeapon() : nullptr;
	// Every montage except the shot needs the hands: reloading, throwing, picking up.
	const UAnimMontage* Playing = Instance->GetCurrentActiveMontage();
	const bool bArmsFree = IsValid(InHand)
		&& (!IsValid(Playing) || Playing == InHand->FireMontage || Playing == InHand->DryFireMontage);
	Inputs.bToolInHand = IsValid(InHand) && !InHand->IsFirearm();
	Inputs.bLeftHandGrip = false;
	if (IsValid(InHand) && InHand->bTwoHanded)
	{
		Inputs.bLeftHandGrip = bArmsFree;
		Inputs.LeftHandGrip = InHand->LeftHandGrip;
	}

	// The barrel is measured in the last pose shown, see UpdateAimPoint.
	Inputs.bAimAtPoint = false;
	const bool bFirearm = IsValid(InHand) && InHand->IsFirearm();
	const UMeshComponent* Gun = bFirearm ? Equipment->GetActiveVisual() : nullptr;
	FVector AimPoint;
	bool bGunUp = false;
	if (IsValid(Gun) && !Inputs.bDown && !Inputs.bGettingUp && Own->TryGetAimPoint(AimPoint))
	{
		const FVector Muzzle = Gun->DoesSocketExist(MuzzleSocket) ? Gun->GetSocketLocation(MuzzleSocket) : Gun->GetComponentLocation();
		const FTransform Component = Instance->GetSkelMeshComponent()->GetComponentTransform();
		// Every gun mesh has its barrel along +Y.
		Inputs.Barrel = Component.InverseTransformVectorNoScale(Gun->GetRightVector()).GetSafeNormal();
		Inputs.BarrelWanted = Component.InverseTransformVectorNoScale(AimPoint - Muzzle).GetSafeNormal();
		Inputs.bAimAtPoint = bArmsFree && !Inputs.Barrel.IsZero() && !Inputs.BarrelWanted.IsZero() && !Own->IsGunBlocked();
		bGunUp = bArmsFree && PourNow <= 0.f && PushHandsNow <= 0.f && Own->IsGunBlocked();
	}
	UpdateGunUp(Gun, IsValid(InHand) && InHand->bTwoHanded, bGunUp, DeltaSeconds);
}

void FEvacBodyAnimGatherer::UpdateGunUp(const UMeshComponent* Gun, const bool bTwoHanded, const bool bUp, const float DeltaSeconds)
{
	if (Inputs.bDown || Inputs.bGettingUp || Inputs.SeatPose != 0)
	{
		// The whole body has changed its pose at once, so there is nothing to ease the hands out of.
		GunUpNow = 0.f;
		return;
	}
	const float Speed = bUp ? EvacGunUp::UpSpeed : EvacGunUp::DownSpeed;
	GunUpNow = FMath::FInterpConstantTo(GunUpNow, bUp ? 1.f : 0.f, DeltaSeconds, Speed);
	if (GunUpNow <= 0.f || PourNow > 0.f)
	{
		return;
	}
	const USkeletalMeshComponent* Body = Instance->GetSkelMeshComponent();
	if (IsValid(Gun))
	{
		// The gun's transform in the hand does not depend on the arms, so the last frame's pose causes no feedback.
		const FTransform Hand = Body->GetSocketTransform(EvacBodyBones::RightHand);
		const FVector BarrelInHand = Hand.InverseTransformVectorNoScale(Gun->GetRightVector());
		const FVector TopInHand = Hand.InverseTransformVectorNoScale(Gun->GetUpVector());
		const FQuat GunWanted = FRotationMatrix::MakeFromXZ(EvacGunUp::Barrel.GetSafeNormal(), EvacGunUp::Top).ToQuat();
		GunUpTurn = GunWanted * FRotationMatrix::MakeFromXZ(BarrelInHand, TopInHand).ToQuat().Inverse();
		bGunUpTwoHanded = bTwoHanded;
	}
	const FVector NeckAt = Body->GetSocketTransform(EvacBodyBones::Neck, RTS_Component).GetLocation();
	const FVector RightAt = NeckAt + EvacGunUp::HandFromNeck;
	const float Alpha = FMath::SmoothStep(0.f, 1.f, GunUpNow);
	const FHandShare Share = ShareHand(Alpha, PushHandsNow);
	Inputs.RightHandIKLocation = FMath::Lerp(RightAt, PushRightHand, Share.ToObject);
	Inputs.RightHandIKRotation = FQuat::Slerp(GunUpTurn, PushRightTurn.Quaternion(), Share.ToObject).Rotator();
	Inputs.RightHandIKAlpha = Share.Alpha;
	if (bGunUpTwoHanded)
	{
		// Inputs.LeftHandGrip keeps the last two-handed weapon's grip.
		const FVector LeftAt = FTransform(GunUpTurn, RightAt).TransformPosition(Inputs.LeftHandGrip.GetLocation());
		Inputs.LeftHandIKLocation = FMath::Lerp(LeftAt, PushLeftHand, Share.ToObject);
		Inputs.LeftHandIKAlpha = Share.Alpha;
	}
}
