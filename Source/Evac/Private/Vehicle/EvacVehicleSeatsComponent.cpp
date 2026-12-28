#include "Vehicle/EvacVehicleSeatsComponent.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/World.h"
#include "Evac.h"
#include "EvacWorldHelpers.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Net/UnrealNetwork.h"
#include "Vehicle/EvacGasCan.h"
#include "Vehicle/EvacRiderComponent.h"
#include "Vehicle/EvacVehicle.h"
#include "Vehicle/EvacVehicleDefinition.h"
#include "Vehicle/EvacVehicleExits.h"
#include "Vehicle/EvacVehicleLockComponent.h"
#include "Vehicle/EvacVehicleRecoveryComponent.h"

#define LOCTEXT_NAMESPACE "EvacVehicle"

namespace EvacVehicleSeats
{
	constexpr float ViewBlendTime = 0.4f;

	/** Used without a definition, km/h. */
	constexpr float DefaultExitSpeedLimit = 10.f;
}

UEvacVehicleSeatsComponent::UEvacVehicleSeatsComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UEvacVehicleSeatsComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UEvacVehicleSeatsComponent, Driver);
	DOREPLIFETIME(UEvacVehicleSeatsComponent, Passenger);
}

void UEvacVehicleSeatsComponent::BeginPlay()
{
	Super::BeginPlay();
	SetUseConditions();

	const AEvacVehicle* Vehicle = GetVehicle();
	if (Vehicle->HasAuthority())
	{
		Vehicle->GetDriverDoor()->OnInteractionCompleted.AddDynamic(this, &UEvacVehicleSeatsComponent::OnDriverDoorUsed);
		Vehicle->GetPassengerDoor()->OnInteractionCompleted.AddDynamic(this, &UEvacVehicleSeatsComponent::OnPassengerDoorUsed);
		Vehicle->GetPassengerDriveDoor()->OnInteractionCompleted.AddDynamic(this, &UEvacVehicleSeatsComponent::OnDriverDoorUsed);
		Vehicle->GetRecovery()->OnTippedChanged.AddUObject(this, &UEvacVehicleSeatsComponent::OnTippedChanged);
		UpdateDoors();
	}
}

AEvacVehicle* UEvacVehicleSeatsComponent::GetVehicle() const
{
	return CastChecked<AEvacVehicle>(GetOwner());
}

void UEvacVehicleSeatsComponent::SetUseConditions()
{
	// The functions are stored in the vehicle's own components, which never outlive this one, so capturing "this" is safe. Every
	// machine calls them, so a prompt shows only when the server would allow the use.
	const AEvacVehicle* Vehicle = GetVehicle();
	// No one gets in with a gas can in hand: the can goes into the tank first.
	const auto CanGetIn = [this](const AEvacSurvivorCharacter* Character)
	{
		return IsValid(Character) && !IsValid(Character->GetCarriedGasCan()) && GetVehicle()->GetLock()->CanPass(Character);
	};
	Vehicle->GetDriverDoor()->SetUseCondition(CanGetIn);
	// A locked door says why. The second point at the passenger's door stays silent, because one message there is enough.
	const auto GetRefusal = [this](const AEvacSurvivorCharacter* Character)
	{
		return GetVehicle()->GetLock()->GetRefusalText(Character);
	};
	Vehicle->GetDriverDoor()->SetRefusalText(GetRefusal);
	Vehicle->GetPassengerDoor()->SetRefusalText(GetRefusal);
	// If the wheel is free but there is no room at its door, the passenger's door leads to the wheel instead of the other seat.
	const auto IsWheelOnlyFromRight = [this](const AEvacSurvivorCharacter* Character)
	{
		return !IsValid(Driver) && FEvacVehicleExits::IsDriverDoorBlocked(GetVehicle(), Character);
	};
	Vehicle->GetPassengerDoor()->SetUseCondition([CanGetIn, IsWheelOnlyFromRight](const AEvacSurvivorCharacter* Character)
	{
		return CanGetIn(Character) && !IsWheelOnlyFromRight(Character);
	});
	Vehicle->GetPassengerDriveDoor()->SetUseCondition([CanGetIn, IsWheelOnlyFromRight](const AEvacSurvivorCharacter* Character)
	{
		return CanGetIn(Character) && IsWheelOnlyFromRight(Character);
	});
}

void UEvacVehicleSeatsComponent::OnDriverDoorUsed(AEvacSurvivorCharacter* Character)
{
	BoardAsDriver(Character);
}

void UEvacVehicleSeatsComponent::OnPassengerDoorUsed(AEvacSurvivorCharacter* Character)
{
	BoardAsPassenger(Character);
}

void UEvacVehicleSeatsComponent::OnTippedChanged()
{
	UpdateDoors();
}

void UEvacVehicleSeatsComponent::UpdateDoors()
{
	const AEvacVehicle* Vehicle = GetVehicle();
	const bool bStands = !Vehicle->GetRecovery()->IsTipped();
	Vehicle->GetDriverDoor()->SetInteractionEnabled(bStands && !IsValid(Driver));
	Vehicle->GetPassengerDoor()->SetInteractionEnabled(bStands && !IsValid(Passenger));
	Vehicle->GetPassengerDriveDoor()->SetInteractionEnabled(bStands && !IsValid(Driver));
}

bool UEvacVehicleSeatsComponent::BoardAsDriver(AEvacSurvivorCharacter* Character)
{
	AEvacVehicle* Vehicle = GetVehicle();
	if (!Vehicle->HasAuthority() || !IsValid(Character) || IsValid(Driver) || Character->IsInVehicle())
	{
		return false;
	}
	// Only a player can take the wheel; bots never drive.
	if (!IsValid(Cast<APlayerController>(Character->GetController())))
	{
		return false;
	}

	UE_LOG(LogEvac, Log, TEXT("%s: %s gets in at the wheel"), *Vehicle->GetName(), *Character->GetName());
	Driver = Character;
	Character->GetRider()->Enter(Vehicle, Vehicle->GetDriverSeat());
	Vehicle->GetLock()->OpenIfNeeded();
	UpdateDoors();
	OnDriverChanged.Broadcast();
	return true;
}

bool UEvacVehicleSeatsComponent::BoardAsPassenger(AEvacSurvivorCharacter* Character)
{
	AEvacVehicle* Vehicle = GetVehicle();
	if (!Vehicle->HasAuthority() || !IsValid(Character) || IsValid(Passenger) || Character->IsInVehicle())
	{
		return false;
	}

	UE_LOG(LogEvac, Log, TEXT("%s: %s gets in as the passenger"), *Vehicle->GetName(), *Character->GetName());
	Passenger = Character;
	Character->GetRider()->Enter(Vehicle, Vehicle->GetPassengerSeat());
	Vehicle->GetLock()->OpenIfNeeded();
	UpdateDoors();

	// A player keeps their character and looks through the vehicle's camera. The bot just rides along.
	UE::Evac::BlendViewTo(Cast<APlayerController>(Character->GetController()), Vehicle, EvacVehicleSeats::ViewBlendTime);
	return true;
}

bool UEvacVehicleSeatsComponent::ExitOccupant(AEvacSurvivorCharacter* Character, const bool bForced)
{
	return ExitOccupantImpl(Character, bForced, nullptr);
}

bool UEvacVehicleSeatsComponent::ExitOccupantToward(AEvacSurvivorCharacter* Character, const FVector& Goal)
{
	return ExitOccupantImpl(Character, /*bForced=*/false, &Goal);
}

bool UEvacVehicleSeatsComponent::ExitOccupantImpl(AEvacSurvivorCharacter* Character, const bool bForced, const FVector* Goal)
{
	AEvacVehicle* Vehicle = GetVehicle();
	const bool bDriver = IsValid(Character) && Character == Driver;
	const bool bPassenger = IsValid(Character) && Character == Passenger;
	if (!Vehicle->HasAuthority() || (!bDriver && !bPassenger))
	{
		return false;
	}

	const UEvacVehicleDefinition* Definition = Vehicle->GetDefinition();
	const float Limit = IsValid(Definition) ? Definition->ExitSpeedLimit : EvacVehicleSeats::DefaultExitSpeedLimit;
	if (!bForced && FMath::Abs(Vehicle->GetForwardSpeedKmh()) > Limit)
	{
		const bool bOwnText = IsValid(Definition) && !Definition->ExitTooFastText.IsEmpty();
		RefuseExit(Character, bOwnText ? Definition->ExitTooFastText : LOCTEXT("ExitTooFast", "Stop to get out"));
		return false;
	}
	FVector ExitLocation = FVector::ZeroVector;
	if (!FEvacVehicleExits::FindFor(Vehicle, Character, bForced, Goal, ExitLocation))
	{
		const bool bOwnText = IsValid(Definition) && !Definition->ExitNoRoomText.IsEmpty();
		RefuseExit(Character, bOwnText ? Definition->ExitNoRoomText : LOCTEXT("ExitNoRoom", "No room to get out"));
		return false;
	}

	// The driver's controller is on the vehicle. A passenger keeps their own the whole time.
	AController* OccupantController = bDriver ? Vehicle->GetController() : Character->GetController();
	UE_LOG(LogEvac, Log, TEXT("%s: %s gets out at %s"), *Vehicle->GetName(), *Character->GetName(), *ExitLocation.ToCompactString());
	EmptySeat(bDriver);

	// Do this before Possess: the controller takes its control rotation from the pawn, so the character has to be out of the seat
	// first.
	const FRotator ExitRotation(0.f, Vehicle->GetActorRotation().Yaw, 0.f);
	Character->GetRider()->Exit(ExitLocation, ExitRotation);
	if (!IsValid(OccupantController))
	{
		return true;
	}
	if (bDriver)
	{
		OccupantController->Possess(Character);
	}
	else
	{
		UE::Evac::BlendViewTo(Cast<APlayerController>(OccupantController), Character, EvacVehicleSeats::ViewBlendTime);
	}
	if (OccupantController->IsPlayerController() && !OccupantController->IsLocalController())
	{
		// That player's connection owns the character again, for the driver too, so the call can reach them.
		Character->GetRider()->ClientPlaceAfterExit(ExitLocation, ExitRotation);
	}
	return true;
}

void UEvacVehicleSeatsComponent::EmptySeat(const bool bDriverSeat)
{
	if (bDriverSeat)
	{
		Driver = nullptr;
		OnDriverChanged.Broadcast();
	}
	else
	{
		Passenger = nullptr;
	}
	UpdateDoors();
}

void UEvacVehicleSeatsComponent::OnRep_Driver()
{
	UE_LOG(LogEvac, Verbose, TEXT("Event: OnDriverChanged %s %s"), *GetNameSafe(GetOwner()), *GetNameSafe(Driver));
	OnDriverChanged.Broadcast();
}

void UEvacVehicleSeatsComponent::RefuseExit(AEvacSurvivorCharacter* Character, const FText& Reason)
{
	UE_LOG(LogEvac, Log, TEXT("%s: %s may not get out: %s"), *GetVehicle()->GetName(), *GetNameSafe(Character), *Reason.ToString());
	if (Character == Driver)
	{
		ClientExitRefused(Reason);
	}
	else if (IsValid(Character))
	{
		Character->GetRider()->ClientShowMessage(Reason);
	}
}

void UEvacVehicleSeatsComponent::ClientExitRefused_Implementation(const FText& Reason)
{
	if (IsValid(Driver))
	{
		Driver->GetRider()->ShowMessage(Reason);
	}
}

void UEvacVehicleSeatsComponent::ServerRequestExit_Implementation()
{
	ExitOccupant(Driver, /*bForced=*/false);
}

int32 UEvacVehicleSeatsComponent::FindNearestTakenSeat(const FVector& Point, const FVector& DriverLocation,
	const FVector& PassengerLocation, const FTaken& Taken)
{
	if (!Taken.bDriver && !Taken.bPassenger)
	{
		return INDEX_NONE;
	}
	if (Taken.bDriver != Taken.bPassenger)
	{
		return Taken.bDriver ? 0 : 1;
	}
	return FVector::DistSquared(Point, DriverLocation) <= FVector::DistSquared(Point, PassengerLocation) ? 0 : 1;
}

AEvacSurvivorCharacter* UEvacVehicleSeatsComponent::GetOccupantHitAt(const FVector& InPoint, float& OutDamageMultiplier) const
{
	const AEvacVehicle* Vehicle = GetVehicle();
	const UEvacVehicleDefinition* Definition = Vehicle->GetDefinition();
	OutDamageMultiplier = IsValid(Definition) ? Definition->CabinDamageMultiplier : 0.5f;
	FTaken Taken;
	Taken.bDriver = IsValid(Driver) && !Driver->IsDead();
	Taken.bPassenger = IsValid(Passenger) && !Passenger->IsDead();
	const int32 Seat = FindNearestTakenSeat(InPoint, Vehicle->GetDriverSeat()->GetComponentLocation(),
		Vehicle->GetPassengerSeat()->GetComponentLocation(), Taken);
	if (Seat == 0)
	{
		return Driver;
	}
	return Seat == 1 ? Passenger.Get() : nullptr;
}

#undef LOCTEXT_NAMESPACE
