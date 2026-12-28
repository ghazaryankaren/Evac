#include "Objectives/EvacMarkerIcons.h"

const FName FEvacMarkerIcons::Helicopter(TEXT("heli"));
const FName FEvacMarkerIcons::Gas(TEXT("gas"));

bool FEvacMarkerIcons::IsKnown(const FName Icon)
{
	static const TSet<FName> Names = { Helicopter, Gas, TEXT("door"), TEXT("pickup"), TEXT("trolley"), TEXT("keys"), TEXT("fence"),
		TEXT("gate"), TEXT("radio"), TEXT("goal") };
	return Names.Contains(Icon);
}
