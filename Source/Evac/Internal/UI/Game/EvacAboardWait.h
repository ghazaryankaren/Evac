#pragma once

#include "CoreMinimal.h"

/**
 * Decides when a player sitting in the helicopter is offered the exit: only while they have somebody to wait for, and only after
 * a short wait, so the offer does not flash up right before liftoff. Kept apart from the HUD so tests can check it without a
 * world.
 */
struct FEvacAboardWait
{
	/** Who is not in the helicopter yet. */
	enum class EMissing : uint8
	{
		/** A player or the bot who is down. Somebody has to go and revive them. */
		Fallen,
		/** A player on their feet. */
		Player,
		/** The bot on its feet. */
		Bot
	};

	/** Returns whether the missing one will get in without help, from this distance. The bot comes from anywhere by itself. */
	static bool CanComeItself(const EMissing Missing, const double Distance)
	{
		return Missing == EMissing::Bot || (Missing == EMissing::Player && Distance < Near);
	}

	/** Call regularly. bWaits is whether this player is aboard and somebody is missing who will not come by themselves. */
	void Update(const bool bWaits, const double Now)
	{
		if (!bWaits)
		{
			Since = -1.0;
		}
		else if (Since < 0.0)
		{
			Since = Now;
		}
	}

	bool ShouldOfferExit(const double Now) const
	{
		return Since >= 0.0 && Now - Since >= OfferAfter;
	}

	/** The exit is offered after a wait this long, s. */
	static constexpr double OfferAfter = 2.0;

	/** A player closer than this is about to get in, cm. */
	static constexpr double Near = 1500.0;

private:
	/** When the wait began. Negative while the player is not waiting. */
	double Since = -1.0;
};
