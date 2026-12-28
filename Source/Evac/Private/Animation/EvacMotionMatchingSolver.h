#pragma once

#include "CoreMinimal.h"
#include "Animation/EvacAnimTypes.h"
#include "EvacMotionMatchingSolver.generated.h"

struct FAnimNodeReference;
struct FEvacAnimInputs;
struct FEvacBodyAnimTuning;
struct FEvacLocomotionSolver;

/**
 * Decides when motion matching drives the legs and with which clips. It takes over with the first movement input; standing, turning in
 * place and jumping stay with the state machine. Worker thread only.
 */
USTRUCT()
struct FEvacMotionMatchingSolver
{
	GENERATED_BODY()

	/** Without clips, the state machine always drives the legs. Called on the game thread while the layers are linked. */
	void SetClips(const FEvacMotionSet& InSet)
	{
		MotionSet = InSet;
	}

	bool HasClips() const;

	/** Call after the locomotion solver. */
	void Update(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const FEvacLocomotionSolver& Locomotion,
		const float DeltaSeconds);

	/** Sets the clips that the motion matching node searches. */
	void SetUpSearch(const FAnimNodeReference& Node);

	/** Always false if the console variable Evac.Anim.MotionMatching is 0. */
	bool IsActive() const
	{
		return bActive;
	}

	/** The character is standing and the stop clip is settling, so the feet stay where the stop left them while the camera turns. */
	bool HoldsFeet() const
	{
		return bActive && StandingTime > 0.f;
	}

	/**
	 * Multiplies the play rate chosen by the search, to make up half of the difference between the speed of the clips and that of
	 * the character.
	 */
	float GetPlayRate() const
	{
		return PlayRate;
	}

	/** Scale of the trajectory that matches it to the speed of the clips. */
	float GetStretch() const
	{
		return Stretch;
	}

private:
	/** Picks the clips for the pace and works out the mismatch between their speed and the character's. */
	void PickClips(const FEvacAnimInputs& Inputs, const FEvacBodyAnimTuning& Tuning, const FEvacLocomotionSolver& Locomotion);

	UPROPERTY(Transient)
	FEvacMotionSet MotionSet;

	/** Clips the search is currently using. */
	UPROPERTY(Transient)
	FEvacMotionClips MotionClips;

	bool bActive = false;
	float PlayRate = 1.f;
	float Stretch = 1.f;

	/** 0 while the character is moving. */
	float StandingTime = 0.f;

	/** Starts large enough for motion matching to begin immediately. */
	float GroundTime = 10.f;
};
