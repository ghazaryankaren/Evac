#include "EvacGameState.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/World.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Evac.h"
#include "Net/UnrealNetwork.h"
#include "Objectives/EvacObjectiveSet.h"

void AEvacGameState::SetObjectiveSet(const UEvacObjectiveSet* InObjectives)
{
	if (!HasAuthority())
	{
		return;
	}
	UE_LOG(LogEvac, Log, TEXT("Game: objectives %s"), *GetNameSafe(InObjectives));
	Objectives = InObjectives;
	ObjectiveIndex = 0;
	AdvanceObjectives();
	ForceNetUpdate();
	TellObjectiveChanged();
}

void AEvacGameState::ReportObjectiveEvent(const FGameplayTag& Event)
{
	if (!HasAuthority() || !Event.IsValid())
	{
		return;
	}
	UE_LOG(LogEvac, Verbose, TEXT("Game: objective event %s"), *Event.ToString());
	ObjectiveEvents.Add(Event);
	AdvanceObjectives();
}

void AEvacGameState::ReportObjective(const UObject* WorldContext, const FGameplayTag& Event)
{
	const UWorld* World = IsValid(WorldContext) ? WorldContext->GetWorld() : nullptr;
	if (AEvacGameState* GameState = IsValid(World) ? World->GetGameState<AEvacGameState>() : nullptr)
	{
		GameState->ReportObjectiveEvent(Event);
	}
}

void AEvacGameState::WithdrawObjective(const UObject* WorldContext, const FGameplayTag& Event)
{
	const UWorld* World = IsValid(WorldContext) ? WorldContext->GetWorld() : nullptr;
	AEvacGameState* GameState = IsValid(World) ? World->GetGameState<AEvacGameState>() : nullptr;
	if (IsValid(GameState) && GameState->HasAuthority())
	{
		UE_LOG(LogEvac, Verbose, TEXT("Game: objective event %s withdrawn"), *Event.ToString());
		GameState->ObjectiveEvents.Remove(Event);
	}
}

void AEvacGameState::ReopenObjective(const FGameplayTag& Event)
{
	if (!HasAuthority())
	{
		return;
	}
	ObjectiveEvents.Remove(Event);
	const int32 Reopened = UEvacObjectiveSet::GoBack(GetStepEvents(), Event, ObjectiveIndex);
	if (Reopened != ObjectiveIndex)
	{
		UE_LOG(LogEvac, Log, TEXT("Game: %s no longer counts, back from objective %d to %d"), *Event.ToString(), ObjectiveIndex + 1,
			Reopened + 1);
		ObjectiveIndex = Reopened;
		ForceNetUpdate();
		TellObjectiveChanged();
	}
}

TArray<FGameplayTag> AEvacGameState::GetStepEvents() const
{
	TArray<FGameplayTag> StepEvents;
	if (IsValid(Objectives))
	{
		for (const FEvacObjectiveStep& Step : Objectives->Steps)
		{
			StepEvents.Add(UEvacObjectiveSet::GetStepEvent(Step, ObjectiveEvents));
		}
	}
	return StepEvents;
}

void AEvacGameState::AdvanceObjectives()
{
	const TArray<FGameplayTag> StepEvents = GetStepEvents();
	const int32 Next = UEvacObjectiveSet::Advance(StepEvents, ObjectiveEvents, ObjectiveIndex);
	if (Next != ObjectiveIndex)
	{
		UE_LOG(LogEvac, Log, TEXT("Game: objective %d of %d done, now at %d"), ObjectiveIndex + 1, StepEvents.Num(), Next + 1);
		ObjectiveIndex = Next;
		ForceNetUpdate();
		TellObjectiveChanged();
	}
}

int32 AEvacGameState::GetObjectiveIndexFor(const AEvacSurvivorCharacter* Survivor) const
{
	if (!IsValid(Objectives))
	{
		return ObjectiveIndex;
	}
	const UEvacEquipmentComponent* Equipment = IsValid(Survivor) ? Survivor->GetEquipment() : nullptr;
	const bool bArmed = IsValid(Equipment) && Equipment->HasAnyWeapon();
	return UEvacObjectiveSet::GetStepFor(Objectives->Steps, ObjectiveIndex, bArmed);
}

const FEvacObjectiveStep* AEvacGameState::GetObjectiveFor(const AEvacSurvivorCharacter* Survivor) const
{
	const int32 Index = GetObjectiveIndexFor(Survivor);
	const bool bHasStep = IsValid(Objectives) && Objectives->Steps.IsValidIndex(Index);
	return bHasStep ? &Objectives->Steps[Index] : nullptr;
}

void AEvacGameState::StartHoldTimer(const float Duration)
{
	PhaseState.HoldEndTime = GetServerWorldTimeSeconds() + Duration;
	PhaseState.HoldPauseTime = 0.0;
	UE_LOG(LogEvac, Log, TEXT("Game: the hold starts, the helicopter comes in %.0f s"), Duration);
	SetPhase(EEvacMatchPhase::Hold);
}

void AEvacGameState::AnnounceWave(const FText& Direction, const float SecondsAhead)
{
	WaveWarning.Direction = Direction;
	WaveWarning.ArrivalTime = GetServerWorldTimeSeconds() + SecondsAhead;
	WaveWarning.bAnnounced = true;
	ForceNetUpdate();
	TellWaveAnnounced();
}

void AEvacGameState::SetHoldPaused(const bool bPaused)
{
	if (!IsHoldRunning() || bPaused == IsHoldPaused())
	{
		return;
	}
	UE_LOG(LogEvac, Log, TEXT("Game: the clock of the hold %s, %.1f s left"), bPaused ? TEXT("stops") : TEXT("goes on"),
		GetHoldSecondsLeft());
	const double Now = GetServerWorldTimeSeconds();
	if (bPaused)
	{
		PhaseState.HoldPauseTime = Now;
	}
	else
	{
		const double Pause = Now - PhaseState.HoldPauseTime;
		PhaseState.HoldEndTime += Pause;
		WaveWarning.ArrivalTime += Pause;
		PhaseState.HoldPauseTime = 0.0;
	}
	ForceNetUpdate();
	TellHoldPauseChanged();
}

void AEvacGameState::LoseHold()
{
	PhaseState.HoldEndTime = 0.0;
	PhaseState.HoldPauseTime = 0.0;
	WaveWarning = FEvacWaveWarning();
	SetPhase(EEvacMatchPhase::InProgress);
}

void AEvacGameState::FinishHold(const FVector& InLandingCenter, const float InLandingRadius)
{
	PhaseState.LandingCenter = InLandingCenter;
	PhaseState.LandingRadius = InLandingRadius;
	UE_LOG(LogEvac, Log, TEXT("Game: the hold is over, the helicopter lands at %s (radius %.0f cm)"),
		*InLandingCenter.ToCompactString(), InLandingRadius);
	SetPhase(EEvacMatchPhase::Boarding);
}

void AEvacGameState::StartDeparture(const float Delay)
{
	if (!PhaseState.bDeparted)
	{
		PhaseState.bDeparted = true;
		PhaseState.LiftOffTime = GetServerWorldTimeSeconds() + FMath::Max(Delay, 0.f);
		UE_LOG(LogEvac, Log, TEXT("Game: everybody is aboard, the helicopter lifts off in %.1f s"), Delay);
		SetPhase(EEvacMatchPhase::Departure);
	}
}

float AEvacGameState::GetDepartureSeconds() const
{
	return static_cast<float>(GetServerWorldTimeSeconds() - PhaseState.LiftOffTime);
}

void AEvacGameState::StartMatchClock()
{
	PhaseState.MatchStartTime = GetServerWorldTimeSeconds();
	ForceNetUpdate();
}

void AEvacGameState::EndMatch()
{
	if (!IsMatchOver())
	{
		PhaseState.MatchEndTime = GetServerWorldTimeSeconds();
		UE_LOG(LogEvac, Log, TEXT("Game: the match is over after %.0f s"), GetMatchSeconds());
		SetPhase(EEvacMatchPhase::Over);
	}
}

float AEvacGameState::GetMatchSeconds() const
{
	const double EndTime = IsMatchOver() ? PhaseState.MatchEndTime : GetServerWorldTimeSeconds();
	return static_cast<float>(FMath::Max(0.0, EndTime - PhaseState.MatchStartTime));
}

bool AEvacGameState::IsInLandingZone(const FVector& Location) const
{
	const bool bHasZone = IsHoldFinished() && PhaseState.LandingRadius > 0.f;
	return bHasZone && FVector::Dist2D(Location, PhaseState.LandingCenter) <= PhaseState.LandingRadius;
}

float AEvacGameState::GetHoldSecondsLeft() const
{
	const double Now = IsHoldPaused() ? PhaseState.HoldPauseTime : GetServerWorldTimeSeconds();
	return IsHoldRunning() ? static_cast<float>(FMath::Max(0.0, PhaseState.HoldEndTime - Now)) : 0.f;
}

bool AEvacGameState::TryGetIncomingWave(FText& OutDirection) const
{
	const bool bShown = GetWaveWarningSecondsLeft() > 0.f;
	if (bShown)
	{
		OutDirection = WaveWarning.Direction;
	}
	return bShown;
}

float AEvacGameState::GetWaveWarningSecondsLeft() const
{
	// The warning stays on screen this long after the wave has arrived, s.
	constexpr double WarningAfterArrival = 2.0;
	if (!WaveWarning.bAnnounced || IsHoldFinished() || IsHoldPaused())
	{
		return 0.f;
	}
	return static_cast<float>(FMath::Max(0.0, WaveWarning.ArrivalTime + WarningAfterArrival - GetServerWorldTimeSeconds()));
}

void AEvacGameState::SetPhase(const EEvacMatchPhase NewPhase)
{
	const bool bHoldLost = IsHoldRunning() && NewPhase == EEvacMatchPhase::InProgress;
	if (!ensureMsgf(NewPhase > PhaseState.Phase || bHoldLost, TEXT("Game: the match cannot go from %s to %s"),
			*UEnum::GetValueAsString(PhaseState.Phase), *UEnum::GetValueAsString(NewPhase)))
	{
		return;
	}
	PhaseState.Phase = NewPhase;
	ForceNetUpdate();
	TellPhaseChanged();
}

void AEvacGameState::TellPhaseChanged() const
{
	UE_LOG(LogEvac, Verbose, TEXT("Event: OnMatchPhaseChanged %s, %s"), *UEnum::GetValueAsString(PhaseState.Phase),
		*UEnum::GetValueAsString(GetLocalRole()));
	OnMatchPhaseChanged.Broadcast(PhaseState.Phase);
}

void AEvacGameState::TellHoldPauseChanged() const
{
	UE_LOG(LogEvac, Verbose, TEXT("Event: OnHoldPauseChanged %s, %s"), IsHoldPaused() ? TEXT("stopped") : TEXT("running"),
		*UEnum::GetValueAsString(GetLocalRole()));
	OnHoldPauseChanged.Broadcast();
}

void AEvacGameState::OnRep_PhaseState(const FEvacMatchPhaseState& OldState)
{
	if (PhaseState.Phase != OldState.Phase)
	{
		TellPhaseChanged();
	}
	if (PhaseState.IsHoldPaused() != OldState.IsHoldPaused())
	{
		TellHoldPauseChanged();
	}
}

void AEvacGameState::OnRep_Objective()
{
	TellObjectiveChanged();
}

void AEvacGameState::OnRep_WaveWarning()
{
	TellWaveAnnounced();
}

void AEvacGameState::TellObjectiveChanged() const
{
	UE_LOG(LogEvac, Verbose, TEXT("Event: OnObjectiveChanged %s %d, %s"), *GetNameSafe(Objectives), ObjectiveIndex,
		*UEnum::GetValueAsString(GetLocalRole()));
	OnObjectiveChanged.Broadcast();
}

void AEvacGameState::TellWaveAnnounced() const
{
	UE_LOG(LogEvac, Verbose, TEXT("Event: OnWaveAnnounced %s, %s"), *WaveWarning.Direction.ToString(),
		*UEnum::GetValueAsString(GetLocalRole()));
	OnWaveAnnounced.Broadcast();
}

void AEvacGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvacGameState, PhaseState);
	DOREPLIFETIME(AEvacGameState, WaveWarning);
	DOREPLIFETIME(AEvacGameState, Objectives);
	DOREPLIFETIME(AEvacGameState, ObjectiveIndex);
}
