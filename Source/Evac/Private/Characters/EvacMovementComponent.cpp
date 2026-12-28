#include "Characters/EvacMovementComponent.h"

#include "Characters/EvacCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacAimComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "GameFramework/Character.h"
#include "Vehicle/EvacVehicle.h"
#include "World/EvacCharacterSubsystem.h"
#include "World/EvacWalkZoneSubsystem.h"

namespace EvacMovement
{
	/** Two survivors are apart only with this much space between their capsules, cm. */
	constexpr double ApartGap = 4.0;

	/** A turn smaller than this counts as done, degrees. */
	constexpr float TurnTolerance = 0.01f;
}

namespace
{
	/** A saved move that also stores the sprint and the aim. */
	class FSavedMove_Evac : public FSavedMove_Character
	{
	public:
		using Super = FSavedMove_Character;

		virtual void Clear() override
		{
			Super::Clear();
			bSavedSprintRequested = false;
			bSavedAimRequested = false;
		}

		virtual void SetMoveFor(ACharacter* Character, const float InDeltaTime, FVector const& NewAccel,
			FNetworkPredictionData_Client_Character& ClientData) override
		{
			Super::SetMoveFor(Character, InDeltaTime, NewAccel, ClientData);

			if (const UEvacMovementComponent* Movement = Cast<UEvacMovementComponent>(Character->GetCharacterMovement()))
			{
				bSavedSprintRequested = Movement->IsSprintRequested();
				bSavedAimRequested = Movement->IsAimRequested();
			}
		}

		virtual uint8 GetCompressedFlags() const override
		{
			uint8 Flags = Super::GetCompressedFlags();
			if (bSavedSprintRequested)
			{
				Flags |= FLAG_Custom_0;
			}
			if (bSavedAimRequested)
			{
				Flags |= FLAG_Custom_1;
			}
			return Flags;
		}

	private:
		bool bSavedSprintRequested = false;
		bool bSavedAimRequested = false;
	};

	/** Makes the engine use our saved move type. */
	class FNetworkPredictionData_Client_Evac : public FNetworkPredictionData_Client_Character
	{
	public:
		using Super = FNetworkPredictionData_Client_Character;

		explicit FNetworkPredictionData_Client_Evac(const UCharacterMovementComponent& ClientMovement)
			: Super(ClientMovement)
		{
		}

		virtual FSavedMovePtr AllocateNewMove() override
		{
			return FSavedMovePtr(new FSavedMove_Evac());
		}
	};
}

UEvacMovementComponent::UEvacMovementComponent()
{
	MaxWalkSpeed = 400.f;
	MinAnalogWalkSpeed = 20.f;

	// Gives the character weight. With the engine defaults the capsule turns around in 0.07 s and stops in a fraction of a
	// second, so the turn and stop animations have no time to play. A slower start, turn and stop give them room.
	MaxAcceleration = 1200.f;
	GroundFriction = 3.f;
	bUseSeparateBrakingFriction = true;
	BrakingFriction = 1.f;
	BrakingDecelerationWalking = 900.f;
	BrakingDecelerationFalling = 1500.f;
	JumpZVelocity = 500.f;
	AirControl = 0.35f;

	// The character always faces the way the camera looks.
	bOrientRotationToMovement = false;
	bUseControllerDesiredRotation = true;
	RotationRate = FRotator(0.f, 720.f, 0.f);

	// When crouched, the character fits behind waist-high cover with their head just above it and moves at walking speed.
	GetNavAgentPropertiesRef().bCanCrouch = true;
	SetCrouchedHalfHeight(68.f);
	MaxWalkSpeedCrouched = 190.f;
	bCanWalkOffLedgesWhenCrouching = true;
}

bool UEvacMovementComponent::CanSprintInCurrentState() const
{
	if (!IsValid(UpdatedComponent) || !IsMovingOnGround() || IsCrouching() || IsInWalkZone())
	{
		return false;
	}
	// Some weapons do not allow sprinting. The client and the server both know the weapon in hand.
	const AEvacCharacter* Own = Cast<AEvacCharacter>(CharacterOwner);
	const UEvacEquipmentComponent* Equipment = IsValid(Own) ? Own->GetEquipment() : nullptr;
	const UEvacWeaponDefinition* InHand = IsValid(Equipment) ? Equipment->GetActiveWeapon() : nullptr;
	if (IsValid(InHand) && !InHand->bCanSprint)
	{
		return false;
	}

	const FVector MoveDirection = Acceleration.GetSafeNormal2D();
	if (MoveDirection.IsNearlyZero())
	{
		return false;
	}

	const FVector FacingDirection = UpdatedComponent->GetForwardVector().GetSafeNormal2D();
	const float MinCos = FMath::Cos(FMath::DegreesToRadians(SprintMaxAngle));
	return FVector::DotProduct(MoveDirection, FacingDirection) >= MinCos;
}

bool UEvacMovementComponent::IsInWalkZone() const
{
	const AEvacSurvivorCharacter* Survivor = Cast<AEvacSurvivorCharacter>(CharacterOwner);
	if (!IsValid(Survivor) || !IsValid(UpdatedComponent))
	{
		return false;
	}
	const UEvacWalkZoneSubsystem* Zones = UEvacWalkZoneSubsystem::Get(this);
	return IsValid(Zones) && Zones->IsInZone(UpdatedComponent->GetComponentLocation());
}

void UEvacMovementComponent::SetTurnsWithMovement(const bool bTurns)
{
	bTurnsWithMovement = bTurns;
	UpdateTurning();
}

void UEvacMovementComponent::SetTurningLocked(const bool bLocked)
{
	bTurningLocked = bLocked;
	UpdateTurning();
}

void UEvacMovementComponent::UpdateTurning()
{
	bOrientRotationToMovement = !bTurningLocked && bTurnsWithMovement;
	bUseControllerDesiredRotation = !bTurningLocked && !bTurnsWithMovement;
}

bool UEvacMovementComponent::IsSprinting() const
{
	return bSprintRequested && CanSprintInCurrentState();
}

void UEvacMovementComponent::ApplyImpactPhysicsForces(const FHitResult& Impact, const FVector& ImpactAcceleration,
	const FVector& ImpactVelocity)
{
	if (IsValid(Impact.GetActor()) && Impact.GetActor()->IsA<AEvacVehicle>())
	{
		return;
	}
	// A loose object gets the character's own speed, less of it the heavier it is. The engine's push is one force for any mass,
	// so a traffic cone touched by a running survivor would fly for meters.
	UPrimitiveComponent* Body = Impact.GetComponent();
	if (IsValid(Body) && Body->IsSimulatingPhysics(Impact.BoneName))
	{
		// Objects up to this mass get the full speed, kg, and slightly more, which keeps them ahead of the feet.
		constexpr float PushedWhole = 25.f;
		constexpr float SpeedShare = 1.1f;
		// Mostly through the center, because a full push at the touched edge makes a barrier hop as high as a person.
		constexpr float MiddleShare = 0.8f;
		constexpr float EdgeShare = 0.2f;
		const float Share = FMath::Min(1.f, PushedWhole / FMath::Max(1.f, Body->GetMass()));
		const FVector Way = (-Impact.ImpactNormal).GetSafeNormal2D();
		const float Wanted = FMath::Max(0.f, static_cast<float>(FVector::DotProduct(ImpactVelocity, Way))) * SpeedShare * Share;
		const float Has = static_cast<float>(FVector::DotProduct(Body->GetPhysicsLinearVelocity(), Way));
		if (Wanted > Has)
		{
			const FVector Push = Way * (Wanted - Has);
			Body->AddImpulse(Push * MiddleShare, Impact.BoneName, /*bVelChange=*/true);
			Body->AddVelocityChangeImpulseAtLocation(Push * EdgeShare, Impact.ImpactPoint, Impact.BoneName);
		}
		return;
	}
	Super::ApplyImpactPhysicsForces(Impact, ImpactAcceleration, ImpactVelocity);
}

void UEvacMovementComponent::SetPathPace(const float Share)
{
	const bool bWasPaced = PathPace > 0.f;
	if (Share > 0.f && !bWasPaced)
	{
		bAccelerationForPathsBeforePace = NavMovementProperties.bUseAccelerationForPaths;
	}
	PathPace = FMath::Clamp(Share, 0.f, 1.f);
	// By default path following sets the velocity itself and gives input only while speeding up. A paced move needs the input,
	// like a player's stick, because the speed and the animation follow from it.
	NavMovementProperties.bUseAccelerationForPaths = PathPace > 0.f ? true : bAccelerationForPathsBeforePace;
}

void UEvacMovementComponent::RequestPathMove(const FVector& MoveInput)
{
	Super::RequestPathMove(PathPace > 0.f ? MoveInput * PathPace : MoveInput);
}

float UEvacMovementComponent::GetLoadSpeedShare() const
{
	const AEvacSurvivorCharacter* Survivor = Cast<AEvacSurvivorCharacter>(CharacterOwner);
	if (!IsValid(Survivor))
	{
		return 1.f;
	}
	const float CarryShare = Survivor->GetCarrySpeedMultiplier();
	// Other players' moves do not arrive here, only the replicated aim does.
	const bool bAims = Survivor->GetLocalRole() == ROLE_SimulatedProxy ? Survivor->IsAimingDownSights() : bAimRequested;
	const UEvacWeaponDefinition* InHand = bAims ? Survivor->GetEquipment()->GetActiveWeapon() : nullptr;
	return IsValid(InHand) ? CarryShare * InHand->AimSpeedMultiplier : CarryShare;
}

float UEvacMovementComponent::GetMaxSpeed() const
{
	const float SpeedShare = GetLoadSpeedShare();
	if (IsSprinting())
	{
		return SprintSpeed * SpeedShare;
	}
	const bool bOtherPlayer = IsValid(CharacterOwner) && CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy;
	if (bOtherPlayer && Velocity.Size2D() > Super::GetMaxSpeed() * SpeedShare)
	{
		// Another player's sprint is not known here, only seen, and the animation needs its speed.
		return Velocity.Size2D();
	}
	// In a walk zone the sprint button gives the normal run. The request travels with every move and the zone is checked by
	// location, so the server and a replayed move agree with the owner. Never faster than outside the zone.
	if (!bSprintRequested && IsMovingOnGround() && IsInWalkZone())
	{
		return FMath::Min(Super::GetMaxSpeed() * SpeedShare, WalkZoneSpeed);
	}
	return Super::GetMaxSpeed() * SpeedShare;
}

void UEvacMovementComponent::UpdateFromCompressedFlags(const uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);

	// Runs for every move that the server gets and for every move that the client replays after a correction. Both use the requests
	// of that move, not the current ones.
	bSprintRequested = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bAimRequested = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
}

void UEvacMovementComponent::MoveAutonomous(const float ClientTimeStamp, const float DeltaTime, const uint8 CompressedFlags,
	const FVector& NewAccel)
{
	Super::MoveAutonomous(ClientTimeStamp, DeltaTime, CompressedFlags, NewAccel);

	const AEvacSurvivorCharacter* Survivor = Cast<AEvacSurvivorCharacter>(CharacterOwner);
	if (IsValid(Survivor) && Survivor->HasAuthority())
	{
		Survivor->GetAim()->NoteMoveOnServer();
	}
}

bool UEvacMovementComponent::ClientUpdatePositionAfterServerUpdate()
{
	// The replay overwrites the requests with those of each old move. Afterward the engine restores only its own inputs.
	const bool bSprintRequestedNow = bSprintRequested;
	const bool bAimRequestedNow = bAimRequested;
	const bool bReplayed = Super::ClientUpdatePositionAfterServerUpdate();
	bSprintRequested = bSprintRequestedNow;
	bAimRequested = bAimRequestedNow;
	return bReplayed;
}

void UEvacMovementComponent::SetFacingOverride(const UObject* Owner, const float Yaw)
{
	FacingOverrideOwner = Owner;
	FacingOverrideYaw = Yaw;
}

void UEvacMovementComponent::ClearFacingOverride(const UObject* Owner)
{
	if (FacingOverrideOwner.Get() == Owner)
	{
		FacingOverrideOwner.Reset();
	}
}

void UEvacMovementComponent::SetPassesTeammates(const UObject* Asker, const bool bPasses)
{
	if (bPasses)
	{
		PassAskers.AddUnique(Asker);
	}
	else
	{
		PassAskers.Remove(Asker);
	}
	UpdatePassing();
}

void UEvacMovementComponent::UpdatePassing()
{
	AEvacSurvivorCharacter* Own = Cast<AEvacSurvivorCharacter>(CharacterOwner);
	PassAskers.RemoveAll([](const TWeakObjectPtr<const UObject>& Asker)
	{
		return !Asker.IsValid();
	});
	if (!IsValid(Own) || (!CanPassTeammates() && PassedThrough.IsEmpty()))
	{
		return;
	}
	if (CanPassTeammates())
	{
		const UEvacCharacterSubsystem* Characters = UEvacCharacterSubsystem::Get(this);
		if (!IsValid(Characters))
		{
			return;
		}
		for (AEvacSurvivorCharacter* Teammate : Characters->GetSurvivors())
		{
			if (Teammate != Own && !PassedThrough.Contains(Teammate))
			{
				PassedThrough.Add(Teammate);
				SetLetThrough(Own, Teammate, true);
			}
		}
		return;
	}
	for (int32 Index = PassedThrough.Num() - 1; Index >= 0; --Index)
	{
		AEvacCharacter* Other = PassedThrough[Index].Get();
		if (IsValid(Other))
		{
			// Solid again only once they are apart.
			if (Other->GetEvacMovement()->CanPassTeammates() || AreTogether(Own, Other))
			{
				continue;
			}
			SetLetThrough(Own, Other, false);
		}
		PassedThrough.RemoveAtSwap(Index);
	}
}

void UEvacMovementComponent::SetLetThrough(AEvacCharacter* Own, AEvacCharacter* Other, const bool bThrough)
{
	if (IsValid(Own) && IsValid(Other))
	{
		// Both ways, so that either of them can move through the other. The floor check ignores the other one too; otherwise two
		// overlapping survivors would seem to have no floor.
		Own->GetCapsuleComponent()->IgnoreActorWhenMoving(Other, bThrough);
		Other->GetCapsuleComponent()->IgnoreActorWhenMoving(Own, bThrough);
	}
}

bool UEvacMovementComponent::AreTogether(const AEvacCharacter* Own, const AEvacCharacter* Other)
{
	if (!IsValid(Own) || !IsValid(Other))
	{
		return false;
	}
	const FVector Between = Other->GetActorLocation() - Own->GetActorLocation();
	const double Radii = Own->GetSimpleCollisionRadius() + Other->GetSimpleCollisionRadius() + EvacMovement::ApartGap;
	const double Heights = Own->GetSimpleCollisionHalfHeight() + Other->GetSimpleCollisionHalfHeight();
	return Between.Size2D() < Radii && FMath::Abs(Between.Z) < Heights;
}

void UEvacMovementComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	UpdatePassing();
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

void UEvacMovementComponent::ClientAdjustPosition_Implementation(float TimeStamp, FVector NewLoc, FVector NewVel,
	FMovementBaseInterfaceData* NewMovementBaseInterfaceData, FName NewBaseBoneName, bool bHasBase, bool bBaseRelativePosition,
	uint8 ServerMovementMode, TOptional<FRotator> OptionalRotation /*= TOptional<FRotator>()*/)
{
	const USceneComponent* Seat = IsValid(UpdatedComponent) ? UpdatedComponent->GetAttachParent() : nullptr;
	const FTransform Seated = IsValid(Seat) ? UpdatedComponent->GetRelativeTransform() : FTransform::Identity;

	// Call it anyway, because it acknowledges the move and replays the later ones.
	Super::ClientAdjustPosition_Implementation(TimeStamp, NewLoc, NewVel, NewMovementBaseInterfaceData, NewBaseBoneName, bHasBase,
		bBaseRelativePosition, ServerMovementMode, OptionalRotation);

	if (IsValid(Seat) && UpdatedComponent->GetAttachParent() == Seat)
	{
		UpdatedComponent->SetRelativeTransform(Seated, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void UEvacMovementComponent::PhysicsRotation(const float DeltaTime)
{
	if (!FacingOverrideOwner.IsValid() || !HasValidData())
	{
		Super::PhysicsRotation(DeltaTime);
		return;
	}

	// As fast as turning toward the camera, but toward the override.
	const FRotator Current = UpdatedComponent->GetComponentRotation();
	const FRotator Desired(0.f, FMath::FixedTurn(Current.Yaw, FacingOverrideYaw, GetDeltaRotation(DeltaTime).Yaw), 0.f);
	if (!Current.Equals(Desired, EvacMovement::TurnTolerance))
	{
		MoveUpdatedComponent(FVector::ZeroVector, Desired, /*bSweep=*/false);
	}
}

void UEvacMovementComponent::SetSimulatedAcceleration(const FVector& InAcceleration)
{
	bHasSimulatedAcceleration = true;
	SimulatedAcceleration = InAcceleration;
	Acceleration = InAcceleration;
}

void UEvacMovementComponent::UpdateProxyAcceleration()
{
	if (bHasSimulatedAcceleration)
	{
		Acceleration = SimulatedAcceleration;
		AnalogInputModifier = ComputeAnalogInputModifier();
		return;
	}
	Super::UpdateProxyAcceleration();
}

float UEvacMovementComponent::GetGroundDistance() const
{
	if (!IsFalling() || !IsValid(CharacterOwner))
	{
		return 0.f;
	}

	if (CachedGroundDistanceFrame == GFrameCounter)
	{
		return CachedGroundDistance;
	}
	CachedGroundDistanceFrame = GFrameCounter;
	CachedGroundDistance = GroundTraceDistance;

	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FVector Start = UpdatedComponent->GetComponentLocation();
	const FVector End = Start - FVector(0.f, 0.f, GroundTraceDistance);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacGroundDistance), /*bInTraceComplex=*/false, CharacterOwner);
	FCollisionResponseParams ResponseParams;
	InitCollisionParams(Params, ResponseParams);

	FHitResult Hit;
	const bool bHit = GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, UpdatedComponent->GetCollisionObjectType(),
		FCollisionShape::MakeCapsule(Radius, HalfHeight), Params, ResponseParams);
	if (bHit)
	{
		CachedGroundDistance = FMath::Max(0.f, Hit.Distance);
	}
	return CachedGroundDistance;
}

FNetworkPredictionData_Client* UEvacMovementComponent::GetPredictionData_Client() const
{
	if (ClientPredictionData == nullptr)
	{
		UEvacMovementComponent* MutableThis = const_cast<UEvacMovementComponent*>(this);
		MutableThis->ClientPredictionData = new FNetworkPredictionData_Client_Evac(*this);
	}
	return ClientPredictionData;
}
