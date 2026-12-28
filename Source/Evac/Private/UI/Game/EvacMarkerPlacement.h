#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

class AEvacSurvivorCharacter;
class UEvacInteractableComponent;

/** Places the HUD's markers. Screen positions and sizes are in layout units. */
struct FEvacMarkerPlacement
{
	/** Gap between a marker and the left, right and bottom edges of the screen. Keeps the whole marker visible. */
	static constexpr float SideMargin = 44.f;

	/** Gap between a marker and the top edge. */
	static constexpr float TopMargin = 130.f;

	/** Gap between the bottom edge and the marker of a target behind the camera. */
	static constexpr float BottomGap = 24.f;

	/**
	 * Returns Place moved below the blocks at the top of the screen, or above those at the bottom, so that the marker covers none
	 * of them. Next to a block the shift comes in gradually, so a marker gliding past does not jump.
	 *
	 * @param Place Bottom center of the marker.
	 * @param Blocks HUD parts to keep clear of. Invalid boxes are skipped.
	 */
	static FVector2D KeepClear(const FVector2D& Place, const FVector2D& Size, const TConstArrayView<FBox2D> Blocks,
		const double ScreenHeight);

	/**
	 * Returns the position along the bottom edge, in pixels, of the marker of a target behind the camera. Keeps it between the
	 * HUD blocks.
	 *
	 * @param ViewportWidth In pixels.
	 * @param Side Direction to the target: -1 is left, 1 is right.
	 * @param Scale Scale of the HUD's layout, 1 on a screen 1080 pixels high.
	 * @param HUDScale Scale of the blocks from the settings, see UEvacUserSettings::GetHUDScale.
	 */
	static float GetBehindMarkerX(const int32 ViewportWidth, const float Side, const float Scale, const float HUDScale);

	/** Converts a distance in cm to the whole meters a marker shows. */
	static int32 ToMeters(const double Distance);

	/**
	 * Returns a vehicle's fuel cap for a survivor who carries a gas can: it is the one spot they have to reach, and it has no
	 * marker of its own. Null for any other target, without a gas can, and while the cap does not accept it.
	 */
	static const UEvacInteractableComponent* FindFuelCap(const AActor* Target, const AEvacSurvivorCharacter* Survivor,
		const TInlineComponentArray<UEvacInteractableComponent*>& Spots);

	/**
	 * Returns the distance on the ground plane from From to where the player has to get: the target's nearest interactable
	 * component or, if it has none, the nearest point of its bounds. The center of a large object can be meters away from there.
	 *
	 * @param Target Null is infinitely far.
	 * @param Bounds Collision bounds of the target.
	 * @param Cap The fuel cap if only it counts, otherwise null.
	 */
	static float GetDistanceToReach(const AActor* Target, const FVector& From, const FBox& Bounds, const UEvacInteractableComponent* Cap,
		const TInlineComponentArray<UEvacInteractableComponent*>& Spots);

	/**
	 * Returns the marker's position above a target.
	 *
	 * @param Target Null gives the world origin.
	 * @param Bounds Collision bounds of the target.
	 * @param Cap The fuel cap if the marker belongs above it, otherwise null.
	 */
	static FVector GetPlaceOver(const AActor* Target, const FBox& Bounds, const UEvacInteractableComponent* Cap);
};
