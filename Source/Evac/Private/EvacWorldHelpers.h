#pragma once

#include "CoreMinimal.h"

class AActor;
class APlayerController;
class UWorld;

/** Small world helpers shared by several classes. */
namespace UE::Evac
{
	inline constexpr float CmPerSecondToKmh = 0.036f;

	/** Returns the server time, s, on any machine: the local time before the game state has arrived, 0 without a world. */
	double GetServerTime(const UWorld* World);

	/**
	 * Whether something that happened at this server time is still news, that is at most MaxAge seconds old. A player who joins, or
	 * comes near again, also receives what happened long ago, and it must not play again for them.
	 */
	bool IsNews(const UWorld* World, const double ServerTime, const double MaxAge);

	/**
	 * Blends a player's view to an actor over BlendTime seconds. The server tells a remote player's client directly, so that the
	 * blend plays there too. Does nothing without a player or an actor.
	 */
	void BlendViewTo(APlayerController* PlayerController, AActor* Target, const float BlendTime);
}
