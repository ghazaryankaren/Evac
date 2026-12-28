#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "EvacDebugLibrary.generated.h"

class AEvacDoor;
class AEvacSurvivorCharacter;
class AEvacVehicle;

/**
 * Shortcuts for editor test scripts. ScriptMethod makes each of them a method of its first argument in Python:
 * vehicle.debug_set_fueled(True), vehicle.is_fueled(), door.reset_door(). The ones that change the game work only on the server.
 */
UCLASS()
class UEvacDebugLibrary final : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Evac|Debug", meta = (ScriptMethod))
	static void DebugSetFueled(AEvacVehicle* Vehicle, bool bNewFueled);

	/**
	 * Puts the character at the wheel on the next tick. A function called from editor Python runs with actor script execution
	 * allowed, so the RPCs sent while boarding would run on the server instead of on the client.
	 */
	UFUNCTION(BlueprintCallable, Category = "Evac|Debug", meta = (ScriptMethod))
	static void DebugBoardAsDriverNextTick(AEvacVehicle* Vehicle, AEvacSurvivorCharacter* Character);

	UFUNCTION(BlueprintCallable, Category = "Evac|Debug", meta = (ScriptMethod))
	static void ResetDoor(AEvacDoor* Door);

	UFUNCTION(BlueprintPure, Category = "Evac|Debug", meta = (ScriptMethod))
	static bool IsFueled(const AEvacVehicle* Vehicle);

	/** 0 to 1, as shown on this machine. */
	UFUNCTION(BlueprintPure, Category = "Evac|Debug", meta = (ScriptMethod))
	static float GetFuelShare(const AEvacVehicle* Vehicle);

	/** Always false on a client. */
	UFUNCTION(BlueprintPure, Category = "Evac|Debug", meta = (ScriptMethod))
	static bool IsTipped(const AEvacVehicle* Vehicle);

	UFUNCTION(BlueprintPure, Category = "Evac|Debug", meta = (ScriptMethod))
	static bool IsLocked(const AEvacVehicle* Vehicle);

	/** Null until the keys are found. */
	UFUNCTION(BlueprintPure, Category = "Evac|Debug", meta = (ScriptMethod))
	static AEvacSurvivorCharacter* GetKeyHolder(const AEvacVehicle* Vehicle);
};
