#pragma once

#include "CoreMinimal.h"

namespace UE::Evac::Inventory
{
	/**
	 * Returns a line about rounds: "23 / 30" or "Rifle rounds: 90 / 180". Format takes {Name}, {Ammo} and {Max}, which is how
	 * many rounds fit, and may leave out {Name}.
	 */
	FText FormatRounds(const FText& Format, const FText& Name, const int32 Rounds, const int32 Max);
}
