#pragma once

#include "CoreMinimal.h"

/** Names of the marker icons, the keys in UEvacMarkerWidget::IconTextures. The two here do not come from an objective step. */
struct FEvacMarkerIcons
{
	static const FName Helicopter;
	static const FName Gas;

	/** Whether an objective step may use this name. The icon maps of the marker and of the objective line contain all such names. */
	static bool IsKnown(const FName Icon);
};
