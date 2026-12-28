#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EvacBloodSubsystem.generated.h"

class UDecalComponent;
class UObject;

/**
 * Tracks the blood stains of a world, oldest first. Everything that draws blood adds its stains here, so they all share one limit, and each
 * world of the process has its own list.
 */
UCLASS()
class UEvacBloodSubsystem final : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Null without a world. */
	static UEvacBloodSubsystem* Get(const UObject* WorldContext);

	/** Destroys the oldest stains until there is room for one more under the limit. */
	void MakeRoom(const int32 MaxStains);

	/** Does nothing for null. */
	void Add(UDecalComponent* Stain);

private:
	TArray<TWeakObjectPtr<UDecalComponent>> Stains;
};
