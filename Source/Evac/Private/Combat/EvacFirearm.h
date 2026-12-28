#pragma once

#include "CoreMinimal.h"

class UEvacWeaponDefinition;
struct FGameplayAbilityActorInfo;

namespace UE::Evac::Firearm
{
	/** Null with a tool or empty hands. */
	const UEvacWeaponDefinition* GetFirearmInHand(const FGameplayAbilityActorInfo* ActorInfo);
}
