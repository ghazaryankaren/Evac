#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "EvacAnimDebugLibrary.generated.h"

class UAnimInstance;

/**
 * Tells automated checks and debug text which animation state is active. The engine's own getter takes an index known only to the
 * compiled graph and crashes on a wrong one, so this library uses the name of the state machine.
 */
UCLASS()
class UEvacAnimDebugLibrary final : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** None without an instance, without such a machine, or before its first run. Game thread only. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Debug")
	static FName GetCurrentStateName(const UAnimInstance* AnimInstance, FName MachineName);
};
