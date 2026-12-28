#include "Match/EvacReturnComponent.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/World.h"
#include "Evac.h"
#include "GameFramework/PlayerController.h"
#include "Match/EvacReturnSpots.h"
#include "Match/EvacSurvivalRules.h"
#include "TimerManager.h"
#include "Vehicle/EvacVehicle.h"
#include "World/EvacCheckpoint.h"
#include "World/EvacMissionSubsystem.h"

void UEvacReturnComponent::OnSurvivorFell()
{
	// Shortest delay for a timer, s, because one with a delay of 0 would never run.
	constexpr float ShortestDelay = 0.01f;
	const TArray<AEvacSurvivorCharacter*> Survivors = AEvacSurvivorCharacter::FindAll(GetWorld());
	int32 Fallen = 0;
	for (const AEvacSurvivorCharacter* Each : Survivors)
	{
		Fallen += Each->IsDead() ? 1 : 0;
	}
	const bool bAllDown = FEvacSurvivalRules::ShouldReturnToCheckpoint(Survivors.Num(), Fallen);
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	if (bAllDown && !Timers.IsTimerActive(ReturnTimerHandle))
	{
		UE_LOG(LogEvac, Log, TEXT("Game: all %d survivors are down, they come back in %.1f s"), Survivors.Num(), ReturnDelay);
		Timers.SetTimer(ReturnTimerHandle, this, &UEvacReturnComponent::ReturnToCheckpoint,
			FMath::Max(ReturnDelay, ShortestDelay), /*InbLoop=*/false);
	}
}

void UEvacReturnComponent::OnCheckpointReached(AEvacCheckpoint* Checkpoint)
{
	if (!IsValid(Checkpoint))
	{
		return;
	}
	const bool bHaveCurrent = IsValid(LastCheckpoint);
	const int32 CurrentOrder = bHaveCurrent ? LastCheckpoint->GetOrder() : 0;
	if (!FEvacSurvivalRules::ShouldReplaceCheckpoint(bHaveCurrent, CurrentOrder, Checkpoint->GetOrder()))
	{
		return;
	}
	if (LastCheckpoint != Checkpoint)
	{
		UE_LOG(LogEvac, Log, TEXT("Game: checkpoint %s reached (order %d)"), *GetNameSafe(Checkpoint), Checkpoint->GetOrder());
	}
	LastCheckpoint = Checkpoint;
	// The next checkpoint reached on foot replaces the vehicle as the current one. A checkpoint with the same vehicle does not:
	// the passenger may walk into it after the driver has sat down.
	if (DriveVehicle.IsValid() && Checkpoint->GetReturnVehicle() != DriveVehicle.Get())
	{
		UE_LOG(LogEvac, Log, TEXT("Game: checkpoint %s, the survivors come back there, not into %s"), *GetNameSafe(Checkpoint),
			*GetNameSafe(DriveVehicle.Get()));
		DriveVehicle.Reset();
	}
}

void UEvacReturnComponent::OnDriveStarted(AEvacVehicle* Vehicle, AEvacSurvivorCharacter* Driver)
{
	if (DriveVehicle.Get() != Vehicle)
	{
		UE_LOG(LogEvac, Log, TEXT("Game: %s drives %s, the survivors come back into it"), *GetNameSafe(Driver), *GetNameSafe(Vehicle));
	}
	DriveVehicle = Vehicle;
	LastDriver = Driver;
}

void UEvacReturnComponent::ReturnFallenSurvivor(AEvacSurvivorCharacter* Survivor)
{
	// Neither revived nor hurt, because the survivor only found an edge that the level does not close off.
	const TArray<AEvacSurvivorCharacter*> Survivors = AEvacSurvivorCharacter::FindAll(GetWorld());
	const int32 Index = Survivors.IndexOfByKey(Survivor);
	const FVector From = IsValid(Survivor) ? Survivor->GetActorLocation() : FVector::ZeroVector;
	PlaceAtReturnSpot(Survivor, FEvacReturnSpots::FindReturnSpots(GetWorld(), LastCheckpoint, Survivors), FMath::Max(Index, 0));
	UE_LOG(LogEvac, Log, TEXT("Game: %s fell off the map at %s, back at %s (checkpoint %s)"), *GetNameSafe(Survivor),
		*From.ToCompactString(), IsValid(Survivor) ? *Survivor->GetActorLocation().ToCompactString() : TEXT("-"),
		*GetNameSafe(LastCheckpoint));
}

void UEvacReturnComponent::CancelReturn()
{
	GetWorld()->GetTimerManager().ClearTimer(ReturnTimerHandle);
}

void UEvacReturnComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelReturn();
	Super::EndPlay(EndPlayReason);
}

void UEvacReturnComponent::ReturnToCheckpoint()
{
	// Only the survivors are reset here. Dead enemies, collected items and open doors stay as they are. A lost hold resets itself.
	if (const UEvacMissionSubsystem* Mission = UEvacMissionSubsystem::Get(this))
	{
		Mission->OnSurvivorsReturn.Broadcast();
	}
	const TArray<AEvacSurvivorCharacter*> Survivors = AEvacSurvivorCharacter::FindAll(GetWorld());
	if (ReturnIntoVehicle(Survivors))
	{
		return;
	}
	const TArray<FTransform> Spots = FEvacReturnSpots::FindReturnSpots(GetWorld(), LastCheckpoint, Survivors);
	UE_LOG(LogEvac, Log, TEXT("Game: %d survivors come back on foot (checkpoint %s)"), Survivors.Num(), *GetNameSafe(LastCheckpoint));
	for (int32 Index = 0; Index < Survivors.Num(); ++Index)
	{
		PlaceAtReturnSpot(Survivors[Index], Spots, Index);
		Survivors[Index]->Revive(1.f);
	}
}

bool UEvacReturnComponent::ReturnIntoVehicle(const TArray<AEvacSurvivorCharacter*>& Survivors)
{
	AEvacVehicle* Vehicle = DriveVehicle.Get();
	if (!IsValid(Vehicle) || IsValid(Vehicle->GetDriver()) || IsValid(Vehicle->GetPassenger()))
	{
		return false;
	}
	TArray<bool> PlayerFlags;
	for (const AEvacSurvivorCharacter* Survivor : Survivors)
	{
		PlayerFlags.Add(IsValid(Cast<APlayerController>(Survivor->GetController())));
	}
	const int32 DriverIndex = FEvacSurvivalRules::ChooseReturnDriver(PlayerFlags, Survivors.IndexOfByKey(LastDriver.Get()));
	if (DriverIndex == INDEX_NONE)
	{
		return false;
	}

	if (!FEvacReturnSpots::PutOutOfReach(Vehicle))
	{
		UE_LOG(LogEvac, Log, TEXT("Game: no place for %s out of the enemies' reach, the survivors come back on foot"),
			*GetNameSafe(Vehicle));
		return false;
	}

	// Revive them before they sit down: getting up gives the movement back, and the seat takes it away again.
	for (AEvacSurvivorCharacter* Survivor : Survivors)
	{
		Survivor->Revive(1.f);
	}
	if (!Vehicle->BoardAsDriver(Survivors[DriverIndex]))
	{
		UE_LOG(LogEvac, Warning, TEXT("Game: %s cannot sit down at the wheel of %s, the survivors come back on foot"),
			*GetNameSafe(Survivors[DriverIndex]), *GetNameSafe(Vehicle));
		return false;
	}
	for (int32 Index = 0; Index < Survivors.Num(); ++Index)
	{
		if (Index != DriverIndex && !Vehicle->BoardAsPassenger(Survivors[Index]))
		{
			// Without a seat: next to the vehicle where it stands now, or at the last checkpoint.
			const TArray<FTransform> Spots = FEvacReturnSpots::FindVehicleReturnSpots(Vehicle, Survivors);
			PlaceAtReturnSpot(Survivors[Index],
				Spots.IsEmpty() ? FEvacReturnSpots::FindReturnSpots(GetWorld(), LastCheckpoint, Survivors) : Spots, Index);
		}
	}
	UE_LOG(LogEvac, Log, TEXT("Game: back in %s at %s, %s drives"), *GetNameSafe(Vehicle), *Vehicle->GetActorLocation().ToCompactString(),
		*GetNameSafe(Survivors[DriverIndex]));
	return true;
}

void UEvacReturnComponent::PlaceAtReturnSpot(AEvacSurvivorCharacter* Survivor, const TArray<FTransform>& Spots, const int32 Index)
{
	if (!IsValid(Survivor))
	{
		return;
	}
	if (Spots.IsEmpty())
	{
		UE_LOG(LogEvac, Warning, TEXT("Game: nowhere to put %s, the map has neither a checkpoint's spots nor player starts"),
			*GetNameSafe(Survivor));
		return;
	}
	const FTransform& Spot = Spots[Index % Spots.Num()];
	Survivor->TeleportTo(Spot.GetLocation(), Spot.Rotator(), /*bIsATest=*/false, /*bNoCheck=*/true);
	AController* Controller = Survivor->GetController();
	if (!IsValid(Controller))
	{
		return;
	}
	Controller->SetControlRotation(Spot.Rotator());
	if (Controller->IsPlayerController() && !Controller->IsLocalController())
	{
		// The client owns its control rotation, so a guest has to be told.
		Controller->ClientSetRotation(Spot.Rotator());
	}
}
