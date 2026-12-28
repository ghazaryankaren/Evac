#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "GameplayTagContainer.h"
#include "EvacGameState.generated.h"

class AEvacSurvivorCharacter;
class UEvacObjectiveSet;
class UObject;
struct FEvacObjectiveStep;

/** The phase of the match. It only moves forward and may skip a phase, except that a lost hold goes back to InProgress. */
UENUM()
enum class EEvacMatchPhase : uint8
{
	InProgress,
	/** The helicopter has been called by radio. Waves come until it lands. */
	Hold,
	/** The helicopter waits on the pad. */
	Boarding,
	/** Everyone is aboard. The helicopter lifts off and flies away. */
	Departure,
	Over
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnMatchPhaseChangedDelegate, EEvacMatchPhase /*NewPhase*/);

/** The phase of the match and its times in server time, s. */
USTRUCT()
struct FEvacMatchPhaseState
{
	GENERATED_BODY()

	bool IsHoldPaused() const
	{
		return HoldPauseTime > 0.0;
	}

	UPROPERTY()
	EEvacMatchPhase Phase = EEvacMatchPhase::InProgress;

	/**
	 * Everyone is seated in the helicopter. Stays true once the match is over, because the helicopter flies away behind the
	 * results.
	 */
	UPROPERTY()
	bool bDeparted = false;

	UPROPERTY()
	double MatchStartTime = 0.0;

	/** When the helicopter arrives. Set from Hold on. */
	UPROPERTY()
	double HoldEndTime = 0.0;

	/** When the clock of the hold stopped because nobody holds the pad. 0 while it runs. */
	UPROPERTY()
	double HoldPauseTime = 0.0;

	/** When the helicopter lifts off. Set with bDeparted. */
	UPROPERTY()
	double LiftOffTime = 0.0;

	/** Set when the phase becomes Over. */
	UPROPERTY()
	double MatchEndTime = 0.0;

	UPROPERTY()
	FVector LandingCenter = FVector::ZeroVector;

	/** 0 for no landing zone, cm. */
	UPROPERTY()
	float LandingRadius = 0.f;
};

/** The last wave that the players were warned about. */
USTRUCT()
struct FEvacWaveWarning
{
	GENERATED_BODY()

	/** Named as the HUD shows it. */
	UPROPERTY()
	FText Direction;

	/** Server time, s. */
	UPROPERTY()
	double ArrivalTime = 0.0;

	UPROPERTY()
	bool bAnnounced = false;
};

/**
 * What every machine needs to know about the match apart from the characters. The server sets it, and each player's HUD reads it.
 * All times are in server time.
 */
UCLASS()
class AEvacGameState final : public AGameStateBase
{
	GENERATED_BODY()

public:
	EEvacMatchPhase GetPhase() const
	{
		return PhaseState.Phase;
	}

	/** Server only. Starts the hold: the helicopter arrives in Duration seconds. */
	void StartHoldTimer(const float Duration);

	/** Server only. Announces a wave that arrives in SecondsAhead seconds. Direction is the text that the HUD shows. */
	void AnnounceWave(const FText& Direction, const float SecondsAhead);

	/** Server only. Stops the clock of the hold or lets it go on. An announced wave comes later by the length of the stop. */
	void SetHoldPaused(const bool bPaused);

	bool IsHoldPaused() const
	{
		return PhaseState.IsHoldPaused();
	}

	/** Server only. The match goes back to where it was before the radio call. */
	void LoseHold();

	/** Server only. Ends the hold: the helicopter lands and waits. */
	void FinishHold(const FVector& InLandingCenter, const float InLandingRadius);

	/** Server only. Everyone is seated in the helicopter: it lifts off in Delay seconds. Only the first call has an effect. */
	void StartDeparture(const float Delay);

	/**
	 * Returns the time since liftoff, s, by this machine's estimate of the server time. Below 0 before liftoff. Valid only while
	 * IsDeparting.
	 */
	float GetDepartureSeconds() const;

	/** Whether the helicopter is leaving or has left with everyone. Stays true once the match is over. */
	bool IsDeparting() const
	{
		return PhaseState.bDeparted;
	}

	/** Server only. Starts the match clock. Called at the beginning of play. */
	void StartMatchClock();

	/** Server only. Ends the match and stops its clock, so that the results show. */
	void EndMatch();

	bool IsMatchOver() const
	{
		return PhaseState.Phase == EEvacMatchPhase::Over;
	}

	/** Returns the time from the beginning of play to its end, or to now if it is not over, s. */
	float GetMatchSeconds() const;

	/** Whether a location is inside the landing zone, ignoring height. False until the hold is over. */
	bool IsInLandingZone(const FVector& Location) const;

	/**
	 * Returns the time until the helicopter arrives, s, by this machine's estimate of the server time. Stands still while the hold is
	 * paused. 0 when no hold is running.
	 */
	float GetHoldSecondsLeft() const;

	bool IsHoldRunning() const
	{
		return PhaseState.Phase == EEvacMatchPhase::Hold;
	}

	bool IsHoldFinished() const
	{
		return PhaseState.Phase >= EEvacMatchPhase::Boarding;
	}

	/**
	 * Returns the direction of the announced wave. False without one. The warning lasts until a moment after the wave arrives.
	 */
	bool TryGetIncomingWave(FText& OutDirection) const;

	/** Returns the time until that warning goes away, s. 0 without one and while the hold is paused. */
	float GetWaveWarningSecondsLeft() const;

	/** Server only. Sets the map's objectives. Events reported earlier count as well. */
	void SetObjectiveSet(const UEvacObjectiveSet* InObjectives);

	/** Server only. Reports an event to the objectives. They advance past every step that it and the earlier events complete. */
	void ReportObjectiveEvent(const FGameplayTag& Event);

	/** ReportObjectiveEvent for any object in the world. Does nothing on clients and for an empty event. */
	static void ReportObjective(const UObject* WorldContext, const FGameplayTag& Event);

	/**
	 * Withdraws an event before its step comes up, such as when a driver gets out again. A completed step stays completed. Does
	 * nothing on clients.
	 */
	static void WithdrawObjective(const UObject* WorldContext, const FGameplayTag& Event);

	/** Server only. Withdraws an event and goes back to the step it completed. The later events still count. */
	void ReopenObjective(const FGameplayTag& Event);

	/**
	 * Returns the index of this player's current step, or the number of steps when all are done. A player who already has a
	 * weapon does not wait for the other one at the step for picking one up.
	 */
	int32 GetObjectiveIndexFor(const AEvacSurvivorCharacter* Survivor) const;

	/** Returns that step, null without objectives or when all are done. */
	const FEvacObjectiveStep* GetObjectiveFor(const AEvacSurvivorCharacter* Survivor) const;

	const UEvacObjectiveSet* GetObjectiveSet() const
	{
		return Objectives;
	}

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Broadcast on every machine when the match enters a new phase. */
	FOnMatchPhaseChangedDelegate OnMatchPhaseChanged;

	/** Broadcast on every machine when the clock of the hold stops or goes on, see IsHoldPaused. */
	FSimpleMulticastDelegate OnHoldPauseChanged;

	/** Broadcast on every machine when the objectives are set, advance or go back. May fire twice for one change. */
	FSimpleMulticastDelegate OnObjectiveChanged;

	/**
	 * Broadcast on every machine when the players are warned of a new wave, see TryGetIncomingWave. Comes late for a player who
	 * joins later. On a client also when a pause moves the warning or a lost hold clears it.
	 */
	FSimpleMulticastDelegate OnWaveAnnounced;

private:
	/** Server only. Set the times of the new phase first. */
	void SetPhase(const EEvacMatchPhase NewPhase);

	void TellPhaseChanged() const;
	void TellHoldPauseChanged() const;
	void TellObjectiveChanged() const;
	void TellWaveAnnounced() const;

	UFUNCTION()
	void OnRep_PhaseState(const FEvacMatchPhaseState& OldState);

	UFUNCTION()
	void OnRep_Objective();

	UFUNCTION()
	void OnRep_WaveWarning();

	/** Advances past every step whose event has been reported. */
	void AdvanceObjectives();

	/** Server only. Returns the event that finishes each step, given those reported so far. Empty without objectives. */
	TArray<FGameplayTag> GetStepEvents() const;

	UPROPERTY(ReplicatedUsing = OnRep_Objective)
	TObjectPtr<const UEvacObjectiveSet> Objectives;

	UPROPERTY(ReplicatedUsing = OnRep_Objective)
	int32 ObjectiveIndex = 0;

	/** Server only. The events reported so far. */
	TSet<FGameplayTag> ObjectiveEvents;

	UPROPERTY(ReplicatedUsing = OnRep_PhaseState)
	FEvacMatchPhaseState PhaseState;

	UPROPERTY(ReplicatedUsing = OnRep_WaveWarning)
	FEvacWaveWarning WaveWarning;
};
