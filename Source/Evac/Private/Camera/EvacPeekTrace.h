#pragma once

#include "CoreMinimal.h"

class AEvacCharacter;
class UWorld;

/** The trace shared by the parts of the lean-out query. */
namespace UE::Evac::Peek
{
	/**
	 * Whether something that would stop a shot stands between two points. A fence that can be shot through hides no one. The body
	 * of Who, the character looking, does not count. False without a world or a character.
	 */
	bool IsBlocked(const UWorld* World, const AEvacCharacter* Who, const FVector& From, const FVector& To);
}
