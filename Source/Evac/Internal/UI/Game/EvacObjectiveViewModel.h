#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "MVVMViewModelBase.h"
#include "UI/Common/EvacViewModelText.h"
#include "UI/Game/EvacObjectiveCounter.h"
#include "EvacObjectiveViewModel.generated.h"

class AEvacGameState;
class AEvacSurvivorCharacter;
enum class EEvacMatchPhase : uint8;
struct FEvacMissionFacts;
struct FEvacMissionTexts;
struct FEvacObjectiveStep;

/** Kind of a HUD warning. Decides its look. */
UENUM(BlueprintType)
enum class EEvacHUDWarning : uint8
{
	None,
	/** Where the next wave comes from: red, blinking. */
	Wave,
	/** What to do about the teammate, the pad or the helicopter: an orange edge on a dark plate. */
	Teammate,
	/** The teammate is down: red, steady. */
	TeammateDown,
	/** This player is down. The big block in the middle of the screen replaces the warning. */
	Down,
	/** This player is down and the teammate is reviving them. */
	BeingLifted
};

/**
 * What the HUD tells one player to do: the objective and its number, the hold timer, the warning below them and the note about an
 * objective just completed. Updates on match and survivor events, with a timer only for what changes without an event. The
 * setters are public only for UEvacHUDStandIn, whose models follow nobody.
 */
UCLASS(BlueprintType)
class UEvacObjectiveViewModel final : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	/**
	 * Starts showing the match as this survivor sees it. Calling it again with the same one does nothing, so any event may call
	 * it. Null keeps the last values.
	 */
	void Follow(AEvacSurvivorCharacter* NewSurvivor);

	void SetMissionText(const FText& InText)
	{
		UE::Evac::ViewModel::SetText(this, MissionText, InText, ThisClass::FFieldNotificationClassDescriptor::MissionText);
	}
	const FText& GetMissionText() const
	{
		return MissionText;
	}

	void SetObjectiveNumber(const int32 InNumber)
	{
		UE_MVVM_SET_PROPERTY_VALUE(ObjectiveNumber, InNumber);
	}
	int32 GetObjectiveNumber() const
	{
		return ObjectiveNumber;
	}

	void SetObjectiveTotal(const int32 InTotal)
	{
		UE_MVVM_SET_PROPERTY_VALUE(ObjectiveTotal, InTotal);
	}
	int32 GetObjectiveTotal() const
	{
		return ObjectiveTotal;
	}

	void SetObjectiveIcon(const FName InIcon)
	{
		UE_MVVM_SET_PROPERTY_VALUE(ObjectiveIcon, InIcon);
	}
	FName GetObjectiveIcon() const
	{
		return ObjectiveIcon;
	}

	void SetDoneText(const FText& InText)
	{
		UE::Evac::ViewModel::SetText(this, DoneText, InText, ThisClass::FFieldNotificationClassDescriptor::DoneText);
	}
	const FText& GetDoneText() const
	{
		return DoneText;
	}

	void SetHoldTimerVisible(const bool bInVisible)
	{
		UE_MVVM_SET_PROPERTY_VALUE(bHoldTimerVisible, bInVisible);
	}
	bool IsHoldTimerVisible() const
	{
		return bHoldTimerVisible;
	}

	void SetHoldSeconds(const int32 InSeconds)
	{
		UE_MVVM_SET_PROPERTY_VALUE(HoldSeconds, InSeconds);
	}
	int32 GetHoldSeconds() const
	{
		return HoldSeconds;
	}

	void SetWarningText(const FText& InText)
	{
		UE::Evac::ViewModel::SetText(this, WarningText, InText, ThisClass::FFieldNotificationClassDescriptor::WarningText);
	}
	const FText& GetWarningText() const
	{
		return WarningText;
	}

	void SetWarningKind(const EEvacHUDWarning InKind)
	{
		UE_MVVM_SET_PROPERTY_VALUE(WarningKind, InKind);
	}
	EEvacHUDWarning GetWarningKind() const
	{
		return WarningKind;
	}

private:
	void Unfollow();
	void StopTimers();

	/** Reads everything from the match and the survivors. */
	void Refresh();

	/** Objective may be null. */
	void RefreshCounter(const AEvacGameState* GameState, const FEvacObjectiveStep* Objective);

	/** Objective may be null. */
	FEvacMissionFacts GetFacts(const AEvacGameState* GameState, const FEvacObjectiveStep* Objective) const;

	static FEvacMissionTexts GetTexts();

	/** Sets the timer for the next change here that has no event, or clears it. */
	void ScheduleRefresh(const AEvacGameState* GameState);

	void OnMatchPhaseChanged(const EEvacMatchPhase NewPhase);
	void OnMissionChanged();

	/** Listens to the survivors now in play. */
	void OnSurvivorsChanged();

	TWeakObjectPtr<AEvacSurvivorCharacter> Survivor;

	FEvacObjectiveCounter Counter;

	FTimerHandle RefreshTimerHandle;

	/** The objective, or the helicopter timer during the hold. If empty, nothing is shown. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Objective", meta = (AllowPrivateAccess = "true"))
	FText MissionText;

	/** Number of the current objective, starting at 1. 0 if the map has none, and the counter is hidden. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Objective", meta = (AllowPrivateAccess = "true"))
	int32 ObjectiveNumber = 0;

	/** Total number of objectives, including the hold and boarding. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Objective", meta = (AllowPrivateAccess = "true"))
	int32 ObjectiveTotal = 0;

	/** Key in UEvacObjectiveWidget::ObjectiveIcons. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Objective", meta = (AllowPrivateAccess = "true"))
	FName ObjectiveIcon;

	/** Note about an objective just completed ("Gate open"). Empty if there is none to show. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Objective", meta = (AllowPrivateAccess = "true"))
	FText DoneText;

	/** The hold at the radio is running: its timer is visible, and the objective is worded for the hold. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Objective", meta = (AllowPrivateAccess = "true"))
	bool bHoldTimerVisible = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Objective", meta = (AllowPrivateAccess = "true"))
	int32 HoldSeconds = 0;

	/** The warning below the objective, see WarningKind. If empty, nothing is shown. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Objective", meta = (AllowPrivateAccess = "true"))
	FText WarningText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Objective", meta = (AllowPrivateAccess = "true"))
	EEvacHUDWarning WarningKind = EEvacHUDWarning::None;
};
