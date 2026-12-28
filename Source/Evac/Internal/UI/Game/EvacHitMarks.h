#pragma once

#include "CoreMinimal.h"
#include "EvacHitMarks.generated.h"

USTRUCT(BlueprintType)
struct FEvacHitArc
{
	GENERATED_BODY()

	bool operator==(const FEvacHitArc& Other) const
	{
		return Angle == Other.Angle && Strength == Other.Strength;
	}

	/** Degrees clockwise from the top of the ring, which is straight ahead of the camera. */
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float Angle = 0.f;

	/** 1 right after the hit, 0 when gone. */
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float Strength = 0.f;
};

/**
 * Where recent hits on a player came from. Stores world positions instead of angles, so the arcs keep pointing at them while the
 * camera turns. Kept apart from the widget so tests can check it.
 */
struct FEvacHitMarks
{
	/** A hit from nearly the same direction as an earlier one renews that mark. From and Body are world positions, Now is world time. */
	void Note(const FVector& From, const FVector& Body, const double Now);

	/** Returns whether a hit from nearly this direction was noted after Since, a world time. */
	bool HasFrom(const FVector& From, const FVector& Body, const double Since) const;

	/** Also drops the marks whose time is over. InBody is a world position and InNow is world time. OutArcs is emptied first. */
	void GetArcs(const FVector& InBody, const float InViewYaw, const double InNow, TArray<FEvacHitArc>& OutArcs);

	void Reset()
	{
		Marks.Reset();
	}
	int32 Num() const
	{
		return Marks.Num();
	}

	/**
	 * Returns the direction to From, in degrees clockwise from the camera's yaw, -180 to 180; 0 if From is at the body. Measured
	 * around the survivor, not the camera: an enemy behind the survivor can be in front of the camera.
	 */
	static float GetAngle(const FVector& From, const FVector& Body, const float ViewYaw);

	/** Returns the strength of an arc this long after its hit, s: 1 at first, 0 once LifeTime is over. */
	static float GetStrength(const float Age);

	/** Max arcs shown at once. One more replaces the oldest. */
	static constexpr int32 MostMarks = 4;

	/** How long a mark keeps its full strength after its last hit, and how long until it is gone, s. */
	static constexpr float WholeTime = 0.9f;
	static constexpr float LifeTime = 1.5f;

	/** A hit within this many degrees of a mark counts as the same shooter. */
	static constexpr float SameWay = 25.f;

private:
	/** A position the player was hit from, and the world time of the last hit from there. */
	struct FMark
	{
		FVector From = FVector::ZeroVector;
		double At = 0.0;
	};

	void DropOld(const double Now);

	TArray<FMark, TInlineAllocator<MostMarks>> Marks;
};
