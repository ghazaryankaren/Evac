#pragma once

#include "CoreMinimal.h"
#include "AI/EvacAIController.h"
#include "Engine/TimerHandle.h"
#include "EvacBotController.generated.h"

class AEvacSurvivorCharacter;

/**
 * State of the bot's walk out of its player's way. Kept in the controller because several tree tasks share it and the walk
 * outlives them. World times, negative when not set.
 */
struct FEvacGiveWayState
{
	double Since = -1.0;

	/** When the walk ends, whether or not the bot has arrived. */
	double Until = -1.0;

	/** Earliest time for another search after one found no place. */
	double NextTry = -1.0;
};

/** Controls the survivors' bot. Keeps track of its player, the teammate it is going to revive and an enemy in its way. */
UCLASS()
class AEvacBotController final : public AEvacAIController
{
	GENERATED_BODY()

public:
	explicit AEvacBotController(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

#if ENABLE_VISUAL_LOG
	/** Adds the bot's player and their vehicle. */
	virtual void GrabDebugSnapshot(FVisualLogEntry* Snapshot) const override;
#endif

	/** Returns the nearest player's survivor. Null without a player. */
	AEvacSurvivorCharacter* GetLeader() const;

	/**
	 * Returns the fallen teammate that the bot should go and revive now. Null when nobody lies within the bot's range, while the bot has to
	 * fight first, see FEvacReviveRules, and while it still has to get out of a vehicle.
	 */
	AEvacSurvivorCharacter* FindFallenTeammate() const;

	/** The teammate the tree has chosen to revive. Null for nobody. */
	void SetLiftTarget(AEvacSurvivorCharacter* Fallen);

	/** Unlike FindFallenTeammate, returns the choice as is: the teammate may already be back up. */
	const AEvacSurvivorCharacter* GetLiftTarget() const;

	/** World time of the last damage taken. Far in the past if there was none. */
	double GetLastHurtTime() const
	{
		return LastHurtTime;
	}

	/** Makes this enemy the bot's target in place of the current one. Does nothing for null. */
	void TurnOn(AEvacCharacter* Enemy);

	/** Lets the bot and its player walk through each other for a while. */
	void LetLeaderThrough(const float Seconds);

	/** Whether the bot should get into its player's vehicle or is still in one. An enemy on its way to the seat comes first. */
	bool ShouldRideWithLeader() const;

	FEvacGiveWayState& GetGiveWayState()
	{
		return GiveWayState;
	}

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void ListenTo(AEvacCharacter* Own) override;
	virtual void StopListening() override;
	virtual void NoticeAttacker(AActor* Attacker) override;

private:
	void OnWayBlocked(AEvacCharacter* InTheWay);

	/**
	 * Targets a character that blocks the way, in place of any current target. Does nothing for null, a teammate or a dead
	 * character.
	 */
	void FightOff(AEvacCharacter* InTheWay);

	/** Whether the fight started by FightOff is still on: the enemy is alive and near, and time has not run out. */
	bool IsClearingWay() const;

	/** Subscribes to the bot's player, who may have changed, and tells the tree what is new about them. */
	void WatchLeader();

	void OnLeaderChanged();

	/** Tells the StateTree when a teammate to revive or a vehicle to ride in has appeared or gone since the last call. */
	void SendLeaderEvents();

	void StopLettingThrough();

	/** The teammate the bot is going to revive. Null while it fights first or nobody is down. */
	TWeakObjectPtr<AEvacSurvivorCharacter> LiftTarget;

	double LastHurtTime = -1000.0;

	/** Runs while the bot and its player pass through each other. */
	FTimerHandle LetThroughTimerHandle;

	FTimerHandle WatchTimerHandle;

	/** The player whose events the bot is subscribed to. */
	TWeakObjectPtr<AEvacSurvivorCharacter> WatchedLeader;

	/** What the last SendLeaderEvents call found. */
	bool bSentLift = false;
	bool bSentRide = false;

	/** Set by FightOff: the enemy that blocks the bot's way, and the world time until which the bot fights it. */
	TWeakObjectPtr<AEvacCharacter> InWay;
	double ClearWayUntil = -1.0;

	FEvacGiveWayState GiveWayState;
};
