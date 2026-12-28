#include "UI/Game/EvacObjectiveViewModel.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/World.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "EvacGameState.h"
#include "EvacUIText.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Objectives/EvacMarkerIcons.h"
#include "Objectives/EvacObjectiveSet.h"
#include "TimerManager.h"
#include "UI/Game/EvacMissionRules.h"
#include "Waves/EvacHelicopter.h"
#include "World/EvacCharacterSubsystem.h"
#include "World/EvacMissionSubsystem.h"

namespace EvacObjectiveViewModel
{
	AEvacGameState* GetGameState(const UWorld* World)
	{
		return IsValid(World) ? World->GetGameState<AEvacGameState>() : nullptr;
	}

	/**
	 * Whether this survivor will leave with the helicopter. With bHelicopter they have to sit in it, otherwise the landing zone
	 * is enough. False for null.
	 */
	bool IsAboard(const AEvacSurvivorCharacter* Who, const AEvacGameState* GameState, const bool bHelicopter)
	{
		if (!IsValid(Who) || !IsValid(GameState))
		{
			return false;
		}
		if (bHelicopter)
		{
			return IsValid(Who->GetCurrentVehicle()) && Who->GetCurrentVehicle()->IsA<AEvacHelicopter>();
		}
		return GameState->IsInLandingZone(Who->GetActorLocation());
	}
}

void UEvacObjectiveViewModel::Follow(AEvacSurvivorCharacter* NewSurvivor)
{
	const bool bNobodyAlready = !IsValid(NewSurvivor) && Survivor.IsExplicitlyNull();
	if (bNobodyAlready || (IsValid(NewSurvivor) && Survivor == NewSurvivor))
	{
		return;
	}
	Unfollow();
	AEvacGameState* GameState = EvacObjectiveViewModel::GetGameState(GetWorld());
	if (!IsValid(NewSurvivor) || !IsValid(GameState))
	{
		return;
	}
	Survivor = NewSurvivor;
	GameState->OnMatchPhaseChanged.AddUObject(this, &UEvacObjectiveViewModel::OnMatchPhaseChanged);
	GameState->OnHoldPauseChanged.AddUObject(this, &UEvacObjectiveViewModel::OnMissionChanged);
	GameState->OnObjectiveChanged.AddUObject(this, &UEvacObjectiveViewModel::OnMissionChanged);
	GameState->OnWaveAnnounced.AddUObject(this, &UEvacObjectiveViewModel::OnMissionChanged);
	// A player who already has a weapon skips the step of taking one.
	NewSurvivor->GetEquipment()->OnInventoryChanged.AddUObject(this, &UEvacObjectiveViewModel::OnMissionChanged);
	NewSurvivor->GetReviveSpot()->OnUserChanged.AddUObject(this, &UEvacObjectiveViewModel::OnMissionChanged);
	if (UEvacCharacterSubsystem* Characters = UEvacCharacterSubsystem::Get(this))
	{
		Characters->OnSurvivorsChanged.AddUObject(this, &UEvacObjectiveViewModel::OnSurvivorsChanged);
	}
	OnSurvivorsChanged();
}

void UEvacObjectiveViewModel::Unfollow()
{
	StopTimers();
	if (AEvacGameState* GameState = EvacObjectiveViewModel::GetGameState(GetWorld()))
	{
		GameState->OnMatchPhaseChanged.RemoveAll(this);
		GameState->OnHoldPauseChanged.RemoveAll(this);
		GameState->OnObjectiveChanged.RemoveAll(this);
		GameState->OnWaveAnnounced.RemoveAll(this);
	}
	if (UEvacCharacterSubsystem* Characters = UEvacCharacterSubsystem::Get(this))
	{
		Characters->OnSurvivorsChanged.RemoveAll(this);
	}
	for (AEvacSurvivorCharacter* Each : AEvacSurvivorCharacter::FindAll(this))
	{
		Each->OnDownChanged.RemoveAll(this);
	}
	const AEvacSurvivorCharacter* Followed = Survivor.Get();
	Survivor.Reset();
	if (!IsValid(Followed))
	{
		return;
	}
	Followed->GetEquipment()->OnInventoryChanged.RemoveAll(this);
	Followed->GetReviveSpot()->OnUserChanged.RemoveAll(this);
}

void UEvacObjectiveViewModel::StopTimers()
{
	const UWorld* World = GetWorld();
	if (IsValid(World))
	{
		World->GetTimerManager().ClearTimer(RefreshTimerHandle);
	}
}

void UEvacObjectiveViewModel::OnMatchPhaseChanged(const EEvacMatchPhase NewPhase)
{
	Refresh();
}

void UEvacObjectiveViewModel::OnMissionChanged()
{
	Refresh();
}

void UEvacObjectiveViewModel::OnSurvivorsChanged()
{
	for (AEvacSurvivorCharacter* Each : AEvacSurvivorCharacter::FindAll(this))
	{
		Each->OnDownChanged.RemoveAll(this);
		Each->OnDownChanged.AddUObject(this, &UEvacObjectiveViewModel::OnMissionChanged);
	}
	Refresh();
}

void UEvacObjectiveViewModel::Refresh()
{
	const AEvacGameState* GameState = EvacObjectiveViewModel::GetGameState(GetWorld());
	if (!IsValid(GameState) || !Survivor.IsValid())
	{
		return;
	}
	SetHoldTimerVisible(GameState->IsHoldRunning());
	if (GameState->IsHoldRunning())
	{
		SetHoldSeconds(FMath::CeilToInt(GameState->GetHoldSecondsLeft()));
	}

	// The map's objectives count until the hold. A test map may have none.
	const bool bObjectivesCount = GameState->GetPhase() == EEvacMatchPhase::InProgress;
	const FEvacObjectiveStep* Objective = bObjectivesCount ? GameState->GetObjectiveFor(Survivor.Get()) : nullptr;
	RefreshCounter(GameState, Objective);

	const FEvacHUDMission Mission = FEvacMissionRules::Describe(GetFacts(GameState, Objective), GetTexts());
	SetMissionText(Mission.Text);
	SetWarningText(Mission.Warning);
	SetWarningKind(Mission.WarningKind);
	ScheduleRefresh(GameState);
}

void UEvacObjectiveViewModel::RefreshCounter(const AEvacGameState* GameState, const FEvacObjectiveStep* Objective)
{
	const UEvacObjectiveSet* Set = IsValid(GameState) ? GameState->GetObjectiveSet() : nullptr;
	if (!IsValid(Set) || Set->Steps.IsEmpty())
	{
		SetObjectiveNumber(0);
		SetDoneText(FText::GetEmpty());
		return;
	}
	const int32 NumSteps = Set->Steps.Num();
	const int32 Index = GameState->GetObjectiveIndexFor(Survivor.Get());
	SetObjectiveTotal(FEvacObjectiveCounter::GetTotal(NumSteps));
	SetObjectiveNumber(FEvacObjectiveCounter::GetNumber(NumSteps, Index, GameState->GetPhase()));
	SetObjectiveIcon(Objective != nullptr ? Objective->MarkerIcon : FEvacMarkerIcons::Helicopter);
	SetDoneText(Counter.UpdateNote(Set->Steps, Index, GetWorld()->GetTimeSeconds()));
}

FEvacMissionFacts UEvacObjectiveViewModel::GetFacts(const AEvacGameState* GameState, const FEvacObjectiveStep* Objective) const
{
	FEvacMissionFacts Facts;
	const AEvacSurvivorCharacter* Followed = Survivor.Get();
	if (!IsValid(Followed) || !IsValid(GameState))
	{
		return Facts;
	}
	if (Objective != nullptr)
	{
		Facts.Objective = Objective->Text;
	}
	Facts.bDown = Followed->IsDead();
	Facts.bBeingLifted = IsValid(Followed->GetReviveSpot()->GetCurrentUser());
	Facts.Phase = GameState->GetPhase();
	Facts.HoldSecondsLeft = FMath::CeilToInt(GameState->GetHoldSecondsLeft());
	Facts.bHoldPaused = GameState->IsHoldPaused();
	Facts.bWaveComes = GameState->TryGetIncomingWave(Facts.WaveDirection);

	const UEvacMissionSubsystem* Things = UEvacMissionSubsystem::Get(this);
	const bool bBoarding = Facts.Phase == EEvacMatchPhase::Boarding;
	const bool bHelicopter = IsValid(Things) && IsValid(Things->GetHelicopter());
	Facts.bAboard = bBoarding && EvacObjectiveViewModel::IsAboard(Followed, GameState, bHelicopter);
	for (const AEvacSurvivorCharacter* Each : AEvacSurvivorCharacter::FindAll(this))
	{
		if (Each == Followed)
		{
			continue;
		}
		Facts.bTeammateDown |= Each->IsDead();
		if (bBoarding)
		{
			const bool bAboard = EvacObjectiveViewModel::IsAboard(Each, GameState, bHelicopter);
			Facts.bFallenHoldsHelicopter |= Each->IsDead() && (bHelicopter || bAboard);
			Facts.bTeammateOutside |= !bAboard;
		}
	}
	return Facts;
}

FEvacMissionTexts UEvacObjectiveViewModel::GetTexts()
{
	FEvacMissionTexts Texts;
	Texts.HoldTimerFormat = UE_EVAC_UI_TEXT("HUD.HoldTimer");
	Texts.WaveWarningFormat = UE_EVAC_UI_TEXT("HUD.WaveWarning");
	Texts.ReturnToPad = UE_EVAC_UI_TEXT("HUD.ReturnToPad");
	Texts.HoldDone = UE_EVAC_UI_TEXT("HUD.HoldDone");
	Texts.GetToHelicopter = UE_EVAC_UI_TEXT("HUD.GetToHelicopter");
	Texts.LiftTeammate = UE_EVAC_UI_TEXT("HUD.LiftTeammate");
	Texts.WaitForTeammate = UE_EVAC_UI_TEXT("HUD.WaitTeammate");
	Texts.TeammateDown = UE_EVAC_UI_TEXT("HUD.TeammateDown");
	Texts.Down = UE_EVAC_UI_TEXT("HUD.Down");
	Texts.BeingLifted = UE_EVAC_UI_TEXT("HUD.BeingLifted");
	return Texts;
}

void UEvacObjectiveViewModel::ScheduleRefresh(const AEvacGameState* GameState)
{
	// No event fires when somebody enters the landing zone, so check this often while the helicopter waits, s.
	constexpr float BoardingInterval = 0.25f;
	// Shortest timer delay, s. SetTimer with 0 would clear the timer instead.
	constexpr float ShortestWait = 0.01f;
	constexpr float Never = TNumericLimits<float>::Max();
	if (!IsValid(GameState))
	{
		return;
	}
	float Wait = Never;
	if (GameState->IsHoldRunning() && !GameState->IsHoldPaused())
	{
		// The number on screen changes when the time left drops to the next whole second.
		const float Left = GameState->GetHoldSecondsLeft();
		Wait = Left - (FMath::CeilToFloat(Left) - 1.f);
	}
	else if (GameState->GetPhase() == EEvacMatchPhase::Boarding)
	{
		Wait = BoardingInterval;
	}
	const UWorld* World = GetWorld();
	const float WarningLeft = GameState->GetWaveWarningSecondsLeft();
	const float NoteLeft = static_cast<float>(Counter.GetNoteSecondsLeft(World->GetTimeSeconds()));
	for (const float Left : { WarningLeft, NoteLeft })
	{
		if (Left > 0.f)
		{
			Wait = FMath::Min(Wait, Left);
		}
	}

	FTimerManager& Timers = World->GetTimerManager();
	if (Wait < Never)
	{
		Timers.SetTimer(RefreshTimerHandle, this, &UEvacObjectiveViewModel::Refresh, FMath::Max(Wait, ShortestWait), /*InbLoop=*/false);
	}
	else
	{
		Timers.ClearTimer(RefreshTimerHandle);
	}
}
