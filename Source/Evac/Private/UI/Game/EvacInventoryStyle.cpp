#include "UI/Game/EvacInventoryStyle.h"

namespace UE::Evac::Inventory
{
	FText FormatRounds(const FText& Format, const FText& Name, const int32 Rounds, const int32 Max)
	{
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Name"), Name);
		Arguments.Add(TEXT("Ammo"), FText::AsNumber(Rounds));
		Arguments.Add(TEXT("Max"), FText::AsNumber(Max));
		return FText::Format(Format, Arguments);
	}
}
