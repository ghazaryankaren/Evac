#pragma once

#include "CoreMinimal.h"

class AEvacCharacter;
class AEvacSurvivorCharacter;
class UEvacInteractableComponent;
struct FEvacAIAgent;
struct FNavigationPath;

/**
 * How the bot moves around its leader, the player it follows. Kept out of the tree tasks because both fighting and following use
 * it. Functions that take a leader or a bot return a neutral value for null.
 */
namespace UE::Evac::BotMoves
{
	/** Delay before retrying a hold interaction that did not start because it was refused or someone else is using it, s. */
	inline constexpr float HoldRetryTime = 0.5f;

	/** Keeps the bot from standing so close that its leader cannot get past it in a narrow corridor. */
	namespace BotRoom
	{
		/** The bot never stands closer to its leader than this, whether following or fighting. */
		constexpr float Min = 250.f;

		/** The same limit directly behind the leader's view: past the 3 m camera boom and the length of a rifle. */
		constexpr float Behind = 450.f;

		/** Closer than this, the leader is walking into the bot: two capsules plus a margin. */
		constexpr float Press = 125.f;

		/** A walk out of the way lasts at most this long. */
		constexpr double GiveWayTime = 3.0;

		/** A bot pressed by its leader lets them through for this long at a time. */
		constexpr float LetThroughTime = 1.f;

		/** Closer than this to the spot a door is used from, the bot is blocking it: two capsules plus a margin. */
		constexpr float OnUseSpot = 110.f;

		/** To clear that spot, the bot moves at least this far from it. */
		constexpr float OffUseSpot = 170.f;

		/** The bot keeps at least this far from the leader's path to that spot. */
		constexpr float OffWayToSpot = 90.f;
	}

	/**
	 * Returns the direction the leader wants to go: their movement input, or their velocity if there is none. Zero when they
	 * stand still.
	 */
	FVector GetLeaderDirection(const AEvacSurvivorCharacter* Leader);

	bool IsLeaderComing(const AEvacSurvivorCharacter* Leader, const AEvacCharacter* Bot);

	/** Returns how close to the leader the bot may stand. It has to stay farther away behind their view, where the camera is. */
	float GetRoomFor(const AEvacSurvivorCharacter* Leader, const AEvacCharacter* Bot);

	/**
	 * Returns the acceptance radius for following the leader. Meant for a move with bStopOnOverlap false, whose arrival test adds
	 * only the leader's capsule.
	 */
	float GetFollowAcceptance(const AEvacSurvivorCharacter* Leader, const AEvacCharacter* Bot);

	/** Whether a person can walk the path right now. The navmesh runs through closed doors, so having a path is not enough. */
	bool IsPathOpen(const FNavigationPath& Path, const AEvacCharacter* Walker);

	/** Returns the distance from a place to the straight line between two points, on the ground plane. */
	float GetDistanceToWay(const FVector& Place, const FVector& From, const FVector& To);

	/**
	 * Finds what the leader could not use with the bot standing at a place: a door, a gate or something to push whose use spot is
	 * within InRoom of it. Once the leader is walking to that spot, their path to it counts too. Returns null if the place blocks
	 * nothing; OutSpot is then meaningless.
	 */
	const UEvacInteractableComponent* FindThingInWay(const AEvacSurvivorCharacter* InLeader, const FVector& InPlace, const float InRoom,
		FVector& OutSpot);

	/**
	 * Why the bot has to give way to its leader now, and the reference points for choosing where to go. Exists only on the stack
	 * during one GiveWayToLeader call.
	 */
	struct FGiveWayNeed
	{
		FVector BotAt = FVector::ZeroVector;
		FVector LeaderAt = FVector::ZeroVector;

		/** Between the two on the ground plane. */
		float Distance = 0.f;

		/** The leader's direction of movement, or from the leader to the bot when they stand still. */
		FVector Ahead = FVector::ZeroVector;

		FVector Side = FVector::ZeroVector;

		/** The leader is walking into the bot. */
		bool bPressed = false;

		/** The leader is approaching the bot and is already closer than BotRoom::Min. */
		bool bComing = false;

		/** What the leader needs to use from where the bot stands, null for nothing. */
		const UEvacInteractableComponent* Thing = nullptr;

		FVector UseSpot = FVector::ZeroVector;
	};

	FString DescribeGiveWay(const FGiveWayNeed& Need);

	/** Returns the places the bot could step aside to, best first. */
	TArray<FVector, TInlineAllocator<12>> GetPlacesOutOfWay(const FGiveWayNeed& Need);

	/** Whether a place is out of the leader's way: beside their line of movement, well ahead of them or behind them. */
	bool IsOutOfWay(const FGiveWayNeed& Need, const FVector& Place);

	/**
	 * Continues the walk out of the way and ends it when its time is up. Distance is to the leader on the ground plane. Returns
	 * false if no such walk is in progress.
	 */
	bool ContinueGivingWay(const FEvacAIAgent& Agent, const AEvacSurvivorCharacter* Leader, const float Distance);

	/** Starts walking to the first reachable place that is out of the way. Returns false if there is none. */
	bool WalkOutOfWay(const FEvacAIAgent& Agent, const AEvacSurvivorCharacter* Leader, const FGiveWayNeed& Need);

	/**
	 * Makes the bot give way when its leader walks into it, approaches it, stands too close, or needs the spot it is standing on.
	 * While the leader pushes into the bot, the two pass through each other, so the bot can never trap its leader. Returns true
	 * while the bot is walking out of the way: the caller must then leave its movement alone.
	 */
	bool GiveWayToLeader(const FEvacAIAgent& Agent, const AEvacSurvivorCharacter* Leader);
}
