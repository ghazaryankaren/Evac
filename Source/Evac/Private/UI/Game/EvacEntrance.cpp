#include "UI/Game/EvacEntrance.h"

#include "Components/Widget.h"
#include "UI/Common/EvacWidgetHelpers.h"

void FEvacEntrance::Advance(UWidget* Part, const float DeltaTime, const float Seconds, const FVector2D& From)
{
	if (!IsValid(Part) || Time > Seconds)
	{
		return;
	}
	Time += bHeld ? 0.f : UE::Evac::Widgets::LimitEntranceStep(DeltaTime);
	UE::Evac::Widgets::ShowEntrance(Part, Time / Seconds, From);
}
