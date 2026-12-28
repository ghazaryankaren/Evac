#pragma once

#include "CoreMinimal.h"

class UWorld;

/** What a loaded map is still missing before it can be shown. */
enum class EEvacLoadingWait : uint8
{
	Nothing,
	World,
	Levels,
	Player,
	/** The player's survivor. A guest gets it from the host a moment after the map. The menus have none. */
	Survivor,
	Textures,
	PipelineStates,
};

/** Decides when the loading screen can go away. */
struct FEvacLoadingReadiness
{
	/** Returns the first thing still missing. World may be null. */
	static EEvacLoadingWait GetWait(const UWorld* World, const bool bGameMap);

	/**
	 * Returns how long everything has to stay ready before the screen goes away, s: clothes and weapons arrive a few frames after
	 * the survivor. It is longer for the game map, because texture streaming counts what it still wants only a few frames after
	 * the player appears.
	 */
	static float GetSettleTime(const bool bGameMap);

	/** The state of the wait in the current frame. */
	struct FMoment
	{
		/** How long everything has been ready without a break, s. */
		float ReadyFor = 0.f;

		/** Time since the map loaded, except CompiledFor, s. */
		float Waited = 0.f;

		/** How long the screen has waited for the pipeline states, s. */
		float CompiledFor = 0.f;

		bool bFading = false;
		bool bGameMap = false;
	};

	/**
	 * Returns whether the screen has to stay because something is still missing. A screen that is already fading always finishes:
	 * otherwise it would hang half transparent over the game.
	 */
	static bool ShouldStay(const FMoment& Now);

	/** Longest wait for everything except the pipeline states, s. After that the game is shown as it is. */
	static constexpr float MaxWait = 12.f;

	/**
	 * Longest wait for the pipeline states, s. The first launch compiles all of them: half a minute on a fast processor, minutes on a
	 * slow one.
	 */
	static constexpr float MaxCompileWait = 180.f;

	/** For the log. */
	static const TCHAR* GetName(const EEvacLoadingWait Wait);
};
