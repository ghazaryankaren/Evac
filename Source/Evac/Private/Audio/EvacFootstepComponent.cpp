#include "Audio/EvacFootstepComponent.h"

#include "Audio/EvacAudioSettings.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace EvacFootsteps
{
	/** Every sound gets a random pitch between these two, so that steps do not sound alike. */
	constexpr float MinPitch = 0.95f;
	constexpr float MaxPitch = 1.05f;

	/** Plays one of the sounds at a location, heard nearby. Does nothing for an empty list. */
	void PlayOne(const UEvacFootstepComponent* Source, const TArray<TObjectPtr<USoundBase>>& Sounds, const FVector& Location,
		const float Volume)
	{
		if (USoundBase* Sound = UEvacAudioSettings::PickOne(Sounds))
		{
			UEvacAudioSettings::PlayAt(Source, Sound, Location, Volume, FMath::FRandRange(MinPitch, MaxPitch),
				UEvacAudioSettings::GetNearAttenuation());
		}
	}
}

UEvacFootstepComponent::UEvacFootstepComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the animation, so that the bones are where this frame shows them.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UEvacFootstepComponent::BeginPlay()
{
	Super::BeginPlay();
	// A dedicated server has no listener.
	SetComponentTickEnabled(GetNetMode() != NM_DedicatedServer);
}

void UEvacFootstepComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const ACharacter* Character = CastChecked<ACharacter>(GetOwner());
	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	const USkeletalMeshComponent* Mesh = Character->GetMesh();
	UpdateFall(Character, Movement);
	if (!IsValid(Movement) || !Movement->IsMovingOnGround())
	{
		return;
	}
	const float Speed = Character->GetVelocity().Size2D();
	float Volume = Speed < MinSpeed ? 0.f : FMath::GetMappedRangeValueClamped(SpeedRange, VolumeRange, Speed);
	if (Movement->IsCrouching())
	{
		Volume *= CrouchVolume;
	}
	UpdateFoot(Mesh, LeftFoot, LeftSteps, Volume, bLeftLifted);
	UpdateFoot(Mesh, RightFoot, RightSteps, Volume, bRightLifted);
}

void UEvacFootstepComponent::UpdateFall(const ACharacter* Character, const UCharacterMovementComponent* Movement)
{
	// Volume of the softest audible landing.
	constexpr float SoftLandingVolume = 0.5f;
	if (!IsValid(Character) || !IsValid(Movement))
	{
		return;
	}
	const bool bFalling = Movement->IsFalling();
	if (bFalling)
	{
		FallSpeed = FMath::Max(FallSpeed, static_cast<float>(-Character->GetVelocity().Z));
	}
	else if (bWasFalling)
	{
		if (Movement->IsMovingOnGround() && FallSpeed >= MinFallSpeed)
		{
			const float Volume = FMath::GetMappedRangeValueClamped(FVector2D(MinFallSpeed, LoudFallSpeed),
				FVector2D(SoftLandingVolume, 1.f), FallSpeed);
			const FVector Feet = Character->GetActorLocation() - FVector(0.f, 0.f, Character->GetSimpleCollisionHalfHeight());
			EvacFootsteps::PlayOne(this, Landings, Feet, Volume);
		}
		FallSpeed = 0.f;
		// Both feet count as down, or the landing would also sound as a step.
		bLeftLifted = false;
		bRightLifted = false;
	}
	bWasFalling = bFalling;
}

void UEvacFootstepComponent::UpdateFoot(const USkeletalMeshComponent* InMesh, const FName InBone,
	const TArray<TObjectPtr<USoundBase>>& InSounds, const float InVolume, bool& bOutLifted) const
{
	if (!IsValid(InMesh))
	{
		return;
	}
	const float Height = static_cast<float>(InMesh->GetSocketTransform(InBone, RTS_Component).GetLocation().Z);
	if (Height > LiftHeight)
	{
		bOutLifted = true;
	}
	else if (bOutLifted && Height < PlantHeight)
	{
		bOutLifted = false;
		if (InVolume > 0.f)
		{
			EvacFootsteps::PlayOne(this, InSounds, InMesh->GetSocketLocation(InBone), InVolume);
		}
	}
}
