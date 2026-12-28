#include "UI/Common/EvacMenuStyle.h"

#include "Components/Widget.h"

namespace UE::Evac::Menu
{
	bool HasFocus(const UWidget* Widget)
	{
		return IsValid(Widget) && (Widget->HasAnyUserFocus() || Widget->HasFocusedDescendants());
	}
}
