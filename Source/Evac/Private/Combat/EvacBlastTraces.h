#pragma once

#include "CoreMinimal.h"

class AActor;
class UEvacGrenadeDefinition;
class UWorld;

/**
 * What a blast does to the scenery: soot, burned weeds, flying litter. Purely cosmetic, so every machine does it for itself and
 * the pieces land differently on each. FEvacStrike handles what a blast does to characters and objects.
 */
struct FEvacBlastTraces
{
	/** Call it on every machine. Does nothing on a dedicated server. Ignored is the object that blew up. */
	static void Leave(UWorld* World, const FVector& Center, const UEvacGrenadeDefinition* Data, const AActor* Ignored);
};
