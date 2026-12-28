#include "Vehicle/EvacRiderComponent.h"

#include "AbilitySystemComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacHitPhysicsComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Evac.h"
#include "EvacGameplayTags.h"
#include "EvacGameState.h"
#include "EvacPlayerController.h"
#include "Interaction/EvacInteractionComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Vehicle/EvacRideable.h"
#include "Vehicle/EvacVehicle.h"
#include "Vehicle/EvacVehicleLockComponent.h"

UEvacRiderComponent::UEvacRiderComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UEvacRiderComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UEvacRiderComponent, Vehicle);
}

void UEvacRiderComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(ExitCheckTimerHandle);
	Super::EndPlay(EndPlayReason);
}

AEvacSurvivorCharacter* UEvacRiderComponent::GetOwningSurvivor() const
{
	return CastChecked<AEvacSurvivorCharacter>(GetOwner());
}

bool UEvacRiderComponent::IsHeld() const
{
	// The deadline is set while the capsule is still inside the vehicle that it just left, see ApplyState.
	return IsValid(Vehicle) || IsValid(GetOwner()->GetAttachParentActor()) || ExitDeadline > 0.0;
}

bool UEvacRiderComponent::IsPlayerDriving() const
{
	const AEvacVehicle* Car = Cast<AEvacVehicle>(Vehicle);
	return IsValid(Car) && Car->GetDriver() == GetOwner() && Car->IsPlayerControlled();
}

void UEvacRiderComponent::Enter(AActor* InVehicle, USceneComponent* Seat)
{
	AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	if (!Survivor->HasAuthority())
	{
		return;
	}
	if (!IsValid(InVehicle) || !IsValid(Seat))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: cannot sit down, vehicle %s, seat %s"), *Survivor->GetName(), *GetNameSafe(InVehicle),
			*GetNameSafe(Seat));
		return;
	}
	UE_LOG(LogEvac, Log, TEXT("%s: gets into %s (%s)"), *Survivor->GetName(), *InVehicle->GetName(), *Seat->GetName());
	Survivor->GetInteraction()->StopInteract();
	// A grenade still in hand would be thrown out through the cab, and a roll would continue in the seat.
	FGameplayTagContainer OnFootAbilities;
	OnFootAbilities.AddTag(UE::Evac::GameplayTags::Ability_Grenade);
	OnFootAbilities.AddTag(UE::Evac::GameplayTags::Ability_Dodge);
	Survivor->GetAbilitySystemComponent()->CancelAbilities(&OnFootAbilities);
	Survivor->StandUpNow();
	Survivor->GetHitPhysics()->Stop();
	Survivor->GetEquipment()->PutWeaponAway();
	Vehicle = InVehicle;
	LastVehicle = InVehicle;
	ApplyState();
	Survivor->AttachToComponent(Seat, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
}

void UEvacRiderComponent::Exit(const FVector& Location, const FRotator& Rotation)
{
	AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	if (!Survivor->HasAuthority() || !IsValid(Vehicle))
	{
		return;
	}
	UE_LOG(LogEvac, Log, TEXT("%s: gets out of %s at %s"), *Survivor->GetName(), *GetNameSafe(Vehicle), *Location.ToCompactString());
	Vehicle = nullptr;
	PlaceAfterExit(Location, Rotation);
	// Getting in holstered the weapon, and the bot has no button to draw it again.
	Survivor->TakeUpWeapon();
}

void UEvacRiderComponent::ThrowOut()
{
	if (AEvacVehicle* Car = Cast<AEvacVehicle>(Vehicle))
	{
		Car->ExitOccupant(GetOwningSurvivor(), /*bForced=*/true);
	}
}

void UEvacRiderComponent::PlaceAfterExit(const FVector& Location, const FRotator& Rotation)
{
	// Leave the seat first and only then turn the collision on, so that nothing collides inside the cab.
	GetOwner()->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	GetOwner()->SetActorLocationAndRotation(Location, Rotation, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	ApplyState();
}

void UEvacRiderComponent::ClientPlaceAfterExit_Implementation(FVector_NetQuantize Location, FRotator Rotation)
{
	// When the detach arrives later, it moves the character back to the seat, see OnAttachmentChanged.
	bPendingPlacement = IsValid(GetOwner()->GetAttachParentActor()) || IsValid(Vehicle);
	PendingLocation = Location;
	PendingRotation = Rotation;
	PlaceAfterExit(Location, Rotation);
}

void UEvacRiderComponent::OnRep_Vehicle()
{
	if (IsValid(Vehicle))
	{
		LastVehicle = Vehicle;
		bPendingPlacement = false;
		// At the wheel the player no longer owns the survivor, so a weapon switch requested just before gets no answer.
		GetOwningSurvivor()->GetEquipment()->StopWaiting();
	}
	ApplyState();
}

void UEvacRiderComponent::OnAttachmentChanged()
{
	// The engine has just applied the last replicated position again, which on the driver's own client is the seat.
	if (bPendingPlacement && !IsValid(GetOwner()->GetAttachParentActor()))
	{
		bPendingPlacement = false;
		GetOwner()->SetActorLocationAndRotation(PendingLocation, PendingRotation, /*bSweep=*/false, nullptr,
			ETeleportType::TeleportPhysics);
	}
	// On other clients the detach may come after Vehicle has changed.
	ApplyState();
}

bool UEvacRiderComponent::IsInsideLastVehicle() const
{
	const AActor* Left = LastVehicle.Get();
	const UPrimitiveComponent* Shape = IsValid(Left) ? Cast<UPrimitiveComponent>(Left->GetRootComponent()) : nullptr;
	if (!IsValid(Shape))
	{
		return false;
	}
	const UCapsuleComponent* Capsule = GetOwningSurvivor()->GetCapsuleComponent();
	return Shape->OverlapComponent(Capsule->GetComponentLocation(), Capsule->GetComponentQuat(), Capsule->GetCollisionShape());
}

void UEvacRiderComponent::ApplyState()
{
	// The collision comes back after this long even inside the vehicle's shape, s.
	constexpr double LongestWait = 2.0;
	// Delay between checks that the character is out of the shape, s.
	constexpr float CheckDelay = 0.05f;
	AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	bool bInVehicle = IsValid(Vehicle) || IsValid(Survivor->GetAttachParentActor());
	if (bInVehicle)
	{
		ExitDeadline = 0.0;
	}
	else if (LastVehicle.IsValid() && IsInsideLastVehicle())
	{
		const double Now = GetWorld()->GetTimeSeconds();
		if (ExitDeadline <= 0.0)
		{
			ExitDeadline = Now + LongestWait;
		}
		if (Now < ExitDeadline)
		{
			bInVehicle = true;
			GetWorld()->GetTimerManager().SetTimer(ExitCheckTimerHandle, this, &UEvacRiderComponent::ApplyState, CheckDelay,
				/*InbLoop=*/false);
		}
	}
	if (!bInVehicle)
	{
		ExitDeadline = 0.0;
		LastVehicle.Reset();
	}
	Survivor->GetCapsuleComponent()->SetCollisionEnabled(
		bInVehicle ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	Survivor->UpdateMovementMode();
	// The helicopter model has no interior, so its passengers are hidden.
	Survivor->SetActorHiddenInGame(Survivor->IsInClosedCabin());

	if (ToldVehicle != Vehicle)
	{
		ToldVehicle = Vehicle;
		UE_LOG(LogEvac, Verbose, TEXT("Event: OnVehicleChanged %s %s"), *Survivor->GetName(), *GetNameSafe(Vehicle));
		OnVehicleChanged.Broadcast();
	}
}

void UEvacRiderComponent::ShowMessage(const FText& Message)
{
	const AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	UE_LOG(LogEvac, Log, TEXT("%s: %s"), *Survivor->GetName(), *Message.ToString());
	if (AEvacPlayerController* Player = AEvacPlayerController::FindFor(Survivor))
	{
		Player->ShowVehicleMessage(Message);
	}
}

void UEvacRiderComponent::ClientShowMessage_Implementation(const FText& Message)
{
	ShowMessage(Message);
}

void UEvacRiderComponent::ServerNoteLocked_Implementation(AEvacVehicle* LockedVehicle)
{
	// A door's prompt reaches a few meters. The server ignores a client that reports from farther away than this, cm.
	constexpr float FarthestDoor = 1000.f;
	if (!IsValid(LockedVehicle) || !LockedVehicle->GetLock()->IsLocked())
	{
		return;
	}
	if (FVector::Dist(GetOwner()->GetActorLocation(), LockedVehicle->GetActorLocation()) < FarthestDoor)
	{
		AEvacGameState::ReportObjective(LockedVehicle, UE::Evac::GameplayTags::Objective_VehicleLocked);
	}
}

void UEvacRiderComponent::ServerRequestExit_Implementation()
{
	if (IEvacRideable* Ride = Cast<IEvacRideable>(Vehicle))
	{
		Ride->LetOut(GetOwningSurvivor(), /*Goal=*/nullptr);
	}
}
