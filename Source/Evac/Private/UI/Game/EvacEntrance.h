#pragma once

#include "CoreMinimal.h"

class UWidget;

/** Entrance animation of a HUD part that slides in from one side. */
struct FEvacEntrance
{
	void Restart()
	{
		Time = 0.f;
	}

	/** Moves the part back to the start. While held, it stays there. */
	void Hold(const bool bHold)
	{
		bHeld = bHold;
		Restart();
	}

	/**
	 * Call every frame. Costs nothing once the part is in place.
	 *
	 * @param From Offset from the part's final position.
	 */
	void Advance(UWidget* Part, const float DeltaTime, const float Seconds, const FVector2D& From);

private:
	/** Time into the entrance, s. */
	float Time = 0.f;

	bool bHeld = false;
};
