#include "Combat/EvacHeldGrenadeComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Combat/EvacGrenadeDefinition.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace EvacHeldGrenade
{
	/** A timer with a delay of zero would never run. */
	constexpr float ShortestDelay = 0.01f;
}

UEvacHeldGrenadeComponent::UEvacHeldGrenadeComponent()
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetVisibility(false);
}

void UEvacHeldGrenadeComponent::BeginPlay()
{
	Super::BeginPlay();
	GetOwningSurvivor()->GetMesh()->OnAnimInitialized.AddUniqueDynamic(this, &UEvacHeldGrenadeComponent::OnBodyAnimInitialized);
	OnBodyAnimInitialized();
}

void UEvacHeldGrenadeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(ReleaseTimerHandle);
	Super::EndPlay(EndPlayReason);
}

AEvacSurvivorCharacter* UEvacHeldGrenadeComponent::GetOwningSurvivor() const
{
	return CastChecked<AEvacSurvivorCharacter>(GetOwner());
}

const UEvacGrenadeDefinition* UEvacHeldGrenadeComponent::GetGrenade() const
{
	const UEvacSurvivorDefinition* Definition = GetOwningSurvivor()->GetSurvivor();
	return IsValid(Definition) ? Definition->Grenade.Get() : nullptr;
}

void UEvacHeldGrenadeComponent::OnBodyAnimInitialized()
{
	if (UAnimInstance* Anim = GetOwningSurvivor()->GetMesh()->GetAnimInstance())
	{
		Anim->OnMontageStarted.AddUniqueDynamic(this, &UEvacHeldGrenadeComponent::OnMontageStarted);
		Anim->OnMontageEnded.AddUniqueDynamic(this, &UEvacHeldGrenadeComponent::OnMontageEnded);
	}
}

void UEvacHeldGrenadeComponent::OnMontageStarted(UAnimMontage* Montage)
{
	const UEvacGrenadeDefinition* Grenade = GetGrenade();
	if (!IsValid(Grenade) || !IsValid(Grenade->Mesh) || !Grenade->IsThrowMontage(Montage))
	{
		return;
	}
	// The bone and the time are those of the throw itself, so the thrown grenade leaves the hand where this one was.
	SetStaticMesh(Grenade->Mesh);
	AttachToComponent(GetOwningSurvivor()->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Grenade->HandBone);
	SetVisibility(true);
	GetWorld()->GetTimerManager().SetTimer(ReleaseTimerHandle, this, &UEvacHeldGrenadeComponent::Hide,
		FMath::Max(EvacHeldGrenade::ShortestDelay, Grenade->ReleaseTime));
}

void UEvacHeldGrenadeComponent::OnMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	const UEvacGrenadeDefinition* Grenade = GetGrenade();
	if (IsValid(Grenade) && Grenade->IsThrowMontage(Montage))
	{
		Hide();
	}
}

void UEvacHeldGrenadeComponent::Hide()
{
	GetWorld()->GetTimerManager().ClearTimer(ReleaseTimerHandle);
	SetVisibility(false);
}
