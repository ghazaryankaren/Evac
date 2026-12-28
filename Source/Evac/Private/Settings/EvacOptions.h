#pragma once

#include "CoreMinimal.h"
#include "EvacOptions.generated.h"

/** Settings screen options that step through a few values. The rows in the widget blueprint are named after them. */
UENUM()
enum class EEvacOption : uint8
{
	Language,
	LargeHUD,
	GamepadLabels,
	VSync,
	FrameLimit,
	/** Overall quality. Sets every option from Shadows to ViewDistance. */
	Quality,
	AntiAliasing,
	RenderScale,
	Shadows,
	/** Global illumination quality. */
	Lighting,
	Reflections,
	Textures,
	Effects,
	Foliage,
	ViewDistance,
	MotionBlur,
	Count UMETA(Hidden)
};

/**
 * Names and values of the options, and stepping through them. A step is applied and saved right away, so the scene behind the
 * screen shows it.
 */
struct FEvacOptions
{
	static FText GetLabel(const EEvacOption Option);

	/** Returns the current value as the player sees it. */
	static FText GetValue(const EEvacOption Option);

	/** Moves the option to its next value (Direction above 0) or its previous one (below 0), wrapping around. */
	static void Step(const EEvacOption Option, const int32 Direction);

	/**
	 * Returns the value after Current (Direction above 0) or before it (below 0), wrapping around. Current may lie between two
	 * values.
	 */
	static int32 GetNextOf(const TConstArrayView<int32> Values, const int32 Current, const int32 Direction);

	/** Returns the engine quality levels that a quality option steps through. For Lighting see UEvacUserSettings::LowestLighting. */
	static TConstArrayView<int32> GetLevelsOf(const EEvacOption Option);
};
