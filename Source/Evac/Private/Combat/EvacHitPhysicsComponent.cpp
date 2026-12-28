#include "Combat/EvacHitPhysicsComponent.h"

#include "Characters/EvacCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "PhysicsControlComponent.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/PhysicsAsset.h"

namespace EvacHitPhysics
{
	/** Name of the plugin's set for the springs and body modifiers of a hit. */
	const FName ControlSet(TEXT("EvacHit"));
}

UEvacHitPhysicsComponent::UEvacHitPhysicsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

USkeletalMeshComponent* UEvacHitPhysicsComponent::GetBody() const
{
	return CastChecked<AEvacCharacter>(GetOwner())->GetMesh();
}

bool UEvacHitPhysicsComponent::CanPlay() const
{
	const USkeletalMeshComponent* Body = GetBody();
	return IsValid(Body->GetPhysicsAsset()) && Body->GetBodyInstance(RootBone) != nullptr;
}

float UEvacHitPhysicsComponent::GetWeightAt(const float Time, const float Hold, const float Fade)
{
	if (Time <= Hold)
	{
		return 1.f;
	}
	if (Fade <= 0.f)
	{
		return 0.f;
	}
	return 1.f - FMath::SmoothStep(0.f, 1.f, FMath::Clamp((Time - Hold) / Fade, 0.f, 1.f));
}

FName UEvacHitPhysicsComponent::FindHitBone(const USkeletalMeshComponent* Body, const FVector& Point, const FVector& Direction) const
{
	if (!IsValid(Body))
	{
		return NAME_None;
	}
	// The hit point is on the capsule, up to half a meter in front of the body, so use the distance to the bullet's line instead.
	FName Best = RootBone;
	double BestDistance = TNumericLimits<double>::Max();
	for (const FName Bone : HitBones)
	{
		if (Body->GetBodyInstance(Bone) == nullptr)
		{
			continue;
		}
		const double Distance = FMath::PointDistToLine(Body->GetBoneLocation(Bone), Direction, Point);
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Bone;
		}
	}
	return Best;
}

void UEvacHitPhysicsComponent::PlayHit(const FVector& Point, const FVector& Direction, const float Strength)
{
	USkeletalMeshComponent* Body = GetBody();
	const FVector Way = Direction.GetSafeNormal();
	if (!CanPlay() || Way.IsNearlyZero())
	{
		return;
	}
	if (!bPlaying)
	{
		Start(Body);
	}
	TimeSinceHit = 0.f;
	Pushes.Add({ FindHitBone(Body, Point, Way), Way * PushSpeed * FMath::Max(0.f, Strength) });
}

void UEvacHitPhysicsComponent::Start(USkeletalMeshComponent* Body)
{
	if (!IsValid(Body))
	{
		return;
	}
	if (!IsValid(Control))
	{
		Control = NewObject<UPhysicsControlComponent>(GetOwner(), TEXT("HitPhysicsControl"), RF_Transient);
		Control->SetupAttachment(GetOwner()->GetRootComponent());
		Control->RegisterComponent();
		// Apply the pushes after the plugin has made the bodies physical this frame.
		AddTickPrerequisiteComponent(Control);
	}
	bPlaying = true;
	Pushes.Reset();

	// Physical, but without any collisions: the capsule keeps the character out of walls, and shots are traced against the
	// capsule.
	for (const ECollisionChannel Channel : { ECC_WorldStatic, ECC_WorldDynamic, ECC_PhysicsBody, ECC_Vehicle, ECC_Destructible, ECC_Pawn })
	{
		Body->SetCollisionResponseToChannel(Channel, ECR_Ignore);
	}
	Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

	FPhysicsControlData Springs;
	Springs.LinearStrength = 0.f;
	Springs.AngularStrength = SpringStrength;
	Springs.AngularDampingRatio = SpringDamping;
	Control->CreateControlsFromSkeletalMeshBelow(Body, RootBone, /*bIncludeSelf=*/true, EPhysicsControlType::ParentSpace, Springs,
		EvacHitPhysics::ControlSet);

	FPhysicsControlModifierData Physical;
	Physical.MovementType = EPhysicsMovementType::Simulated;
	Physical.CollisionType = ECollisionEnabled::QueryAndPhysics;
	Physical.GravityMultiplier = 0.f;
	Physical.PhysicsBlendWeight = 1.f;
	Control->CreateBodyModifiersFromSkeletalMeshBelow(Body, RootBone, /*bIncludeSelf=*/true, EvacHitPhysics::ControlSet, Physical);
	// The plugin gives every body of the mesh full physics weight, including the kinematic legs, which would then trail the
	// animation by a frame. The modifiers set the upper body's own weight every tick.
	Body->SetAllBodiesPhysicsBlendWeight(0.f);
	// Start from the animation's pose and velocity, not from where the bodies were last left.
	Control->ResetBodyModifiersInSetToCachedBoneTransforms(EvacHitPhysics::ControlSet,
		EResetToCachedTargetBehavior::ResetDuringUpdateControls);
	Control->SetComponentTickEnabled(true);
	SetComponentTickEnabled(true);
}

void UEvacHitPhysicsComponent::TickComponent(const float DeltaTime, const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	USkeletalMeshComponent* Body = GetBody();
	if (!bPlaying || !IsValid(Control))
	{
		SetComponentTickEnabled(false);
		return;
	}
	// Not in the same tick that makes the bodies physical: the change of state resets their velocity, and the push with it.
	if (Pushes.Num() > 0 && TimeSinceHit > 0.f)
	{
		const FBodyInstance* Root = Body->GetBodyInstance(RootBone);
		if (Root != nullptr && Root->IsInstanceSimulatingPhysics())
		{
			for (const FPush& Push : Pushes)
			{
				Body->AddImpulse(Push.Velocity, Push.Bone, /*bVelChange=*/true);
			}
			Pushes.Reset();
		}
	}
	TimeSinceHit += DeltaTime;
	const float Weight = GetWeightAt(TimeSinceHit, HoldTime, FadeTime);
	if (Weight <= 0.f)
	{
		Stop();
		return;
	}
	Control->SetBodyModifiersInSetPhysicsBlendWeight(EvacHitPhysics::ControlSet, Weight);
}

void UEvacHitPhysicsComponent::Stop()
{
	SetComponentTickEnabled(false);
	if (!bPlaying)
	{
		return;
	}
	bPlaying = false;
	Pushes.Reset();
	if (IsValid(Control))
	{
		Control->DestroyAllControlsAndBodyModifiers();
		Control->SetComponentTickEnabled(false);
	}
	USkeletalMeshComponent* Body = GetBody();
	Body->SetAllBodiesSimulatePhysics(false);
	Body->SetAllBodiesPhysicsBlendWeight(0.f);
	Body->bBlendPhysics = false;
	CastChecked<AEvacCharacter>(GetOwner())->ResetBodyCollision();
}

void UEvacHitPhysicsComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetComponentTickEnabled(false);
	bPlaying = false;
	Control = nullptr;
	Super::EndPlay(EndPlayReason);
}
