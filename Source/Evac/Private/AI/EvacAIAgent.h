#pragma once

#include "CoreMinimal.h"
#include "AITypes.h"

class AAIController;
class AActor;
class AEvacAIController;
class AEvacBotController;
class AEvacCharacter;
class AEvacSurvivorCharacter;
class UEvacAIDefinition;
class UEvacEnemyDefinition;
struct FGameplayTag;

/**
 * The AI-driven character (an enemy or the bot) that a tree node works on. Shared by StateTree and Behavior Tree nodes so both
 * behave the same. Create it on the stack in every node call and never store it: it holds raw pointers. Check IsValid before
 * calling anything else.
 */
struct FEvacAIAgent
{
	explicit FEvacAIAgent(AAIController* InController);

	/** Whether the controller, the character and the AI data are all present and the character is alive. */
	bool IsValid() const;

	/** Whether the character is following a path. */
	bool IsWalking() const;

	/**
	 * Whether the current move is toward this exact actor. Such a move keeps following the actor, so a node that changes its goal
	 * must issue a new one.
	 */
	bool IsWalkingTo(const AActor* Goal) const;

	/** Whether the character is walking to this actor or to the walkable ground nearest to it (see WalkToward). */
	bool IsWalkingToward(const AActor* Goal) const;

	/**
	 * Walks to an actor and keeps following it. If no path leads there, such as to someone on a ledge or beside a parked vehicle,
	 * walks to the nearest walkable ground instead. Returns true if the character is already there and cannot get any closer.
	 */
	bool WalkToward(AActor* Goal, const float Acceptance) const;

	/**
	 * Walks to the walkable ground nearest to a point that may be off the navmesh, such as the door of a parked vehicle. If the
	 * character itself is off the navmesh, it steps back onto it first. Returns true if the character is already there.
	 */
	bool WalkToNearestGround(const FVector& Goal, const FVector& SearchExtent, const float Acceptance) const;

	/** Walks straight to the nearest spot on the navmesh, without a path. Pathfinding works again from there. */
	void StepOntoNavigation() const;

	bool HasTag(const FGameplayTag& Tag) const;

	/** Null for an enemy. */
	AEvacBotController* GetBotController() const;

	/** Returns the bot's survivor, null for an enemy. */
	AEvacSurvivorCharacter* GetBot() const;

	/** Returns the angle between the body's facing direction and a point, on the ground plane, degrees. */
	float GetAngleTo(const FVector& Point) const;

	/**
	 * Whether a shot from the eyes would reach the target. The target's own vehicle does not block it: the cabin passes hits on
	 * to the occupant. Must agree with AEvacCharacter::CanBeSeenFrom, which the sight sense uses.
	 */
	bool HasLineOfFire(const AEvacCharacter* Target) const;

	/** Null if the controller is not an AEvacAIController. */
	AEvacAIController* Controller = nullptr;

	AEvacCharacter* Character = nullptr;
	const UEvacAIDefinition* Definition = nullptr;

	/** Null for the bot. */
	const UEvacEnemyDefinition* EnemyDefinition = nullptr;
};

/**
 * A run at a target in a vehicle, shared by both kinds of tree. No path leads into a vehicle, so the character runs to the
 * nearest spot beside it, or to where a moving one will be.
 */
struct FEvacSeatedRun
{
	/** Call every frame: it repaths only once that spot has moved far enough. */
	void Tick(const FEvacAIAgent& Agent, const AEvacCharacter* Seated, const float Acceptance);

	/** Where the current run is headed. */
	FVector Goal = FVector::ZeroVector;

	FAIRequestID Move;

	/** Earliest world time for the next path request, s. */
	double NextPathTime = -1.0;
};

/** Shared by the patrol tasks of both kinds of tree. */
struct FEvacPatrolState
{
	/** Starts with a random pause. Returns false if there is no living enemy to patrol. */
	bool Start(AAIController* Controller);

	/** Returns false when there is no living enemy to patrol. */
	bool Tick(AAIController* Controller, const float DeltaTime);

	/** Stops the walk and restores the full pace. Does nothing without a controller. */
	static void Stop(AAIController* Controller);

	float WaitLeft = 0.f;
	bool bWalking = false;
};

/** Shared by the search tasks of both kinds of tree. */
struct FEvacSearchState
{
	/** Heads for the target's last known location. Returns false if the searcher is gone or dead. */
	bool Start(AAIController* Controller, const float LookAroundTime);

	/**
	 * Returns an empty value while the search is on, true once it has found nobody and the enemy has stood down, false if the
	 * searcher is gone or dead.
	 */
	TOptional<bool> Tick(AAIController* Controller, const float TurnInterval, const float DeltaTime);

	/** Stops the walk and clears the focal point, unless a target has taken the focus. Does nothing without a controller. */
	static void Stop(AAIController* Controller);

	float LookLeft = 0.f;

	/** Time until the next turn. */
	float NextTurn = 0.f;

	/** The searcher has reached the last known location, or failed to, and is looking around. */
	bool bArrived = false;
};
