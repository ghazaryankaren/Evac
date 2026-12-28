#include "Characters/EvacDownedComponent.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/PlayerCameraManager.h"
#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Combat/EvacRagdollComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EvacGameplayTags.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UEvacDownedComponent::UEvacDownedComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UEvacDownedComponent::SetSpot(UEvacInteractableComponent* InSpot, const UEvacInteractionDefinition* Interaction)
{
	Spot = InSpot;
	SpotRelative = Spot->GetRelativeTransform();
	// Every machine shows the prompt of the lift by the same rules, and the server runs the lift.
	Spot->SetDefinition(Interaction);
	// The plain capture is safe: the revive spot is a component of the same character and goes with it.
	Spot->SetUseCondition([this](const AEvacSurvivorCharacter* Teammate)
	{
		return IsValid(Teammate) && Teammate != GetOwner() && !Teammate->IsDead() && GetOwningSurvivor()->IsDead();
	});
}

void UEvacDownedComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UEvacDownedComponent, bGetUpOnRevive);
}

void UEvacDownedComponent::BeginPlay()
{
	Super::BeginPlay();
	// The movement ticks before the survivor, so the turn speed set here is for the next frame.
	AddTickPrerequisiteActor(GetOwner());

	AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	FullTurnRate = Survivor->GetEvacMovement()->RotationRate.Yaw;
	Survivor->GetMesh()->OnAnimInitialized.AddUniqueDynamic(this, &UEvacDownedComponent::OnBodyAnimInitialized);
	OnBodyAnimInitialized();
	if (Survivor->HasAuthority())
	{
		Spot->OnInteractionCompleted.AddDynamic(this, &UEvacDownedComponent::OnLiftedBy);
	}
}

void UEvacDownedComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(GetUpTimerHandle);
	Super::EndPlay(EndPlayReason);
}

AEvacSurvivorCharacter* UEvacDownedComponent::GetOwningSurvivor() const
{
	return CastChecked<AEvacSurvivorCharacter>(GetOwner());
}

void UEvacDownedComponent::OnBodyAnimInitialized()
{
	if (UAnimInstance* Anim = GetOwningSurvivor()->GetMesh()->GetAnimInstance())
	{
		Anim->OnMontageEnded.AddUniqueDynamic(this, &UEvacDownedComponent::OnMontageEnded);
	}
}

void UEvacDownedComponent::SetGetUpOnRevive(const bool bInGetUp)
{
	bGetUpOnRevive = bInGetUp;
}

bool UEvacDownedComponent::IsGettingUp() const
{
	return IsValid(GetUpMontage);
}

void UEvacDownedComponent::UpdateSpot()
{
	const AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	if (Survivor->HasAuthority())
	{
		Spot->SetInteractionEnabled(Survivor->IsDead() && !Survivor->GetRagdoll()->IsRagdolling());
	}
}

void UEvacDownedComponent::OnBodyLaidDown()
{
	const AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	FVector Chest;
	float AcrossYaw = 0.f;
	if (Survivor->GetRagdoll()->TryGetChest(Chest, AcrossYaw))
	{
		// The spot faces across the body, so the teammate kneels at its side with the hands on the chest. The height stays as the
		// class sets it, where the prompt is visible.
		const FVector SpotAt(Chest.X, Chest.Y, Survivor->GetActorLocation().Z + SpotRelative.GetLocation().Z);
		Spot->SetWorldLocationAndRotation(SpotAt, FRotator(0.f, AcrossYaw, 0.f));
	}
	if (Survivor->HasAuthority())
	{
		Spot->SetInteractionEnabled(Survivor->IsDead());
	}
}

void UEvacDownedComponent::OnLiftedBy(AEvacSurvivorCharacter* Teammate)
{
	if (IsValid(Teammate))
	{
		Teammate->AddLift();
	}
	const UEvacSurvivorDefinition* Definition = GetOwningSurvivor()->GetSurvivor();
	GetOwningSurvivor()->Revive(IsValid(Definition) ? Definition->ReviveHealthShare : 0.5f, /*bGetUp=*/true);
}

void UEvacDownedComponent::CancelGetUp()
{
	GetWorld()->GetTimerManager().ClearTimer(GetUpTimerHandle);
	GetUpMontage = nullptr;
	GetOwningSurvivor()->GetAbilitySystemComponent()->SetLooseGameplayTagCount(UE::Evac::GameplayTags::State_GettingUp, 0);
}

void UEvacDownedComponent::ComeBack()
{
	// How long after the montage should have ended the get-up ends anyway, in case the montage was interrupted, s.
	constexpr float GetUpMargin = 0.5f;
	// How long the picture takes to come back from black, s.
	constexpr float FadeTime = 0.6f;
	AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	Spot->SetRelativeTransform(SpotRelative);
	if (UAnimMontage* GetUp = Survivor->GetRagdoll()->StopRagdoll(bGetUpOnRevive))
	{
		GetUpMontage = GetUp;
		Survivor->GetAbilitySystemComponent()->SetLooseGameplayTagCount(UE::Evac::GameplayTags::State_GettingUp, 1);
		GetWorld()->GetTimerManager().SetTimer(GetUpTimerHandle, this, &UEvacDownedComponent::FinishGetUp,
			GetUp->GetPlayLength() + GetUpMargin, /*InbLoop=*/false);
		return;
	}
	// At a checkpoint, or if the body never came to rest, the character stands at once. The fade hides the camera jump from where
	// the body lay.
	const APlayerController* Player = Survivor->IsLocallyControlled() ? Cast<APlayerController>(Survivor->GetController()) : nullptr;
	if (IsValid(Player) && IsValid(Player->PlayerCameraManager))
	{
		Player->PlayerCameraManager->StartCameraFade(/*FromAlpha=*/1.f, /*ToAlpha=*/0.f, FadeTime, FLinearColor::Black);
	}
	Survivor->GetEvacMovement()->SetTurningLocked(false);
	Survivor->UpdateMovementMode();
}

void UEvacDownedComponent::OnMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	if (IsValid(Montage) && Montage == GetUpMontage)
	{
		FinishGetUp();
	}
}

void UEvacDownedComponent::FinishGetUp()
{
	GetWorld()->GetTimerManager().ClearTimer(GetUpTimerHandle);
	if (!IsValid(GetUpMontage))
	{
		return;
	}
	AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	GetUpMontage = nullptr;
	Survivor->GetAbilitySystemComponent()->SetLooseGameplayTagCount(UE::Evac::GameplayTags::State_GettingUp, 0);
	if (!Survivor->IsDead())
	{
		Survivor->GetEvacMovement()->SetTurningLocked(false);
		GetUpEndTime = GetWorld()->GetTimeSeconds();
		if (FullTurnRate > 0.f)
		{
			SetComponentTickEnabled(true);
			// The tick starts only with the next frame, and until then the body would turn at full speed.
			UpdateTurn();
		}
		Survivor->UpdateMovementMode();
		Survivor->TakeUpWeapon();
	}
}

void UEvacDownedComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UpdateTurn();
}

void UEvacDownedComponent::UpdateTurn()
{
	// The share of the full turn speed right after the get-up.
	constexpr float FirstTurnShare = 0.15f;
	const float Share = GetUpTurnEaseTime > 0.f ? (GetWorld()->GetTimeSeconds() - GetUpEndTime) / GetUpTurnEaseTime : 1.f;
	const float Eased = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(Share, 0.f, 1.f));
	GetOwningSurvivor()->GetEvacMovement()->RotationRate.Yaw = FullTurnRate * FMath::Lerp(FirstTurnShare, 1.f, Eased);
	if (Share >= 1.f)
	{
		SetComponentTickEnabled(false);
	}
}
