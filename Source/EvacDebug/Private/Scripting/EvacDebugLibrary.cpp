#include "Scripting/EvacDebugLibrary.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/World.h"
#include "EvacDebug.h"
#include "Interaction/EvacDoor.h"
#include "TimerManager.h"
#include "Vehicle/EvacFuelTankComponent.h"
#include "Vehicle/EvacVehicle.h"
#include "Vehicle/EvacVehicleLockComponent.h"
#include "Vehicle/EvacVehicleRecoveryComponent.h"

void UEvacDebugLibrary::DebugSetFueled(AEvacVehicle* Vehicle, bool bNewFueled)
{
	if (!IsValid(Vehicle))
	{
		UE_LOG(LogEvacDebug, Warning, TEXT("DebugSetFueled: no vehicle"));
		return;
	}
	Vehicle->GetFuelTank()->SetFueled(bNewFueled);
}

void UEvacDebugLibrary::DebugBoardAsDriverNextTick(AEvacVehicle* Vehicle, AEvacSurvivorCharacter* Character)
{
	if (!IsValid(Vehicle))
	{
		UE_LOG(LogEvacDebug, Warning, TEXT("DebugBoardAsDriverNextTick: no vehicle"));
		return;
	}
	const TWeakObjectPtr<AEvacSurvivorCharacter> WeakCharacter(Character);
	Vehicle->GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Vehicle, [Vehicle, WeakCharacter]()
	{
		// The weak binding drops the call if the vehicle is destroyed, so Vehicle is valid here.
		UE_LOG(LogEvacDebug, Log, TEXT("%s: debug boarding %s: %d"), *Vehicle->GetName(), *GetNameSafe(WeakCharacter.Get()),
			Vehicle->BoardAsDriver(WeakCharacter.Get()));
	}));
}

void UEvacDebugLibrary::ResetDoor(AEvacDoor* Door)
{
	if (!IsValid(Door))
	{
		UE_LOG(LogEvacDebug, Warning, TEXT("ResetDoor: no door"));
		return;
	}
	Door->ResetDoor();
}

bool UEvacDebugLibrary::IsFueled(const AEvacVehicle* Vehicle)
{
	return IsValid(Vehicle) && Vehicle->GetFuelTank()->IsFueled();
}

float UEvacDebugLibrary::GetFuelShare(const AEvacVehicle* Vehicle)
{
	return IsValid(Vehicle) ? Vehicle->GetFuelTank()->GetShare() : 0.f;
}

bool UEvacDebugLibrary::IsTipped(const AEvacVehicle* Vehicle)
{
	return IsValid(Vehicle) && Vehicle->GetRecovery()->IsTipped();
}

bool UEvacDebugLibrary::IsLocked(const AEvacVehicle* Vehicle)
{
	return IsValid(Vehicle) && Vehicle->GetLock()->IsLocked();
}

AEvacSurvivorCharacter* UEvacDebugLibrary::GetKeyHolder(const AEvacVehicle* Vehicle)
{
	return IsValid(Vehicle) ? Vehicle->GetLock()->GetKeyHolder() : nullptr;
}
