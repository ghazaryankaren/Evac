#pragma once

#include "CoreMinimal.h"

class UWidget;

/** Shared by the menu screens: how the small panels rise, and where the focus is. */
namespace UE::Evac::Menu
{
	inline constexpr double RiseDistance = 19.2;

	/** The small panels over a picture (the pause menu, the quit confirmation): rise time, s, and max title width. */
	inline constexpr float DialogSeconds = 0.29f;
	inline constexpr float DialogTitleWidth = 545.f;

	/** Returns whether the widget or something inside it has user focus. A CommonUI button's focus is on its inner Slate button. */
	bool HasFocus(const UWidget* Widget);
}
