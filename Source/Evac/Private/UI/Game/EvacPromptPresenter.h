#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "UI/Game/EvacAboardWait.h"
#include "EvacPromptPresenter.generated.h"

class AEvacHelicopter;
class AEvacSurvivorCharacter;
class AEvacVehicle;
class APawn;
class APlayerController;
class UEvacInteractionPromptWidget;
class UEvacInteractionViewModel;
struct FEvacSeatFacts;

/**
 * Chooses the prompt on the local player's screen: on foot the one written by the survivor's interaction component, in a vehicle
 * its own.
 *
 * In a vehicle it polls a few times a second, because no event reports the speed, a teammate getting closer or, on a guest, the
 * fuel.
 */
UCLASS(Within = PlayerController)
class UEvacPromptPresenter final : public UObject
{
	GENERATED_BODY()

public:
	static UEvacPromptPresenter* Create(APlayerController* Player);

	/** The widget is created later than this object, once its class has loaded. */
	void SetWidget(UEvacInteractionPromptWidget* InWidget);

	/**
	 * Starts showing this survivor's prompt. Calling it again with the same survivor and pawn does nothing, so any event may call
	 * it. A null survivor shows no prompt.
	 */
	void Follow(AEvacSurvivorCharacter* NewSurvivor);

	/** Shows this prompt instead of the chosen one, until set to null. See UEvacHUDStandIn. */
	void SetStandIn(UEvacInteractionViewModel* InStandIn);

	/** Briefly shows why the server did not let the player out, in place of the seated prompt. */
	void ShowRefusal(const FText& Reason);

private:
	void Unfollow();
	void OnVehicleChanged();
	void OnKeysChanged();

	void Refresh();

	/** Starts polling a few times a second, unless it already does. Only for a vehicle: on foot the events are enough. */
	void StartWatching();

	void StopTimers();

	/** Sets the chosen prompt. Null for none. */
	void Show(UEvacInteractionViewModel* Prompt);

	/** Returns what the widget shows: the stand-in if there is one, otherwise the chosen prompt. Can be null. */
	UEvacInteractionViewModel* GetSeenPrompt() const;

	void WriteSeated(const FEvacSeatFacts& Facts);
	void AddVehicleFacts(const AEvacVehicle* InVehicle, FEvacSeatFacts& OutFacts) const;
	void AddHelicopterFacts(const AEvacHelicopter* InHelicopter, FEvacSeatFacts& OutFacts) const;

	/** Whether somebody who will not come by themselves is still missing from the helicopter. */
	bool HasToWait(const AEvacHelicopter* Helicopter) const;

	TWeakObjectPtr<AEvacSurvivorCharacter> Survivor;

	/** The pawn of the last Follow: the survivor or the vehicle they drive. */
	TWeakObjectPtr<const APawn> Pawn;

	FEvacAboardWait AboardWait;
	FTimerHandle WatchTimerHandle;

	/** See ShowRefusal. */
	FText Refusal;

	/** World time, s. */
	double RefusalUntil = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UEvacInteractionPromptWidget> Widget;

	/** The prompt in a vehicle. Only this class writes it. */
	UPROPERTY(Transient)
	TObjectPtr<UEvacInteractionViewModel> SeatedPrompt;

	/** The last chosen prompt. */
	UPROPERTY(Transient)
	TObjectPtr<UEvacInteractionViewModel> ShownPrompt;

	/** See SetStandIn. */
	UPROPERTY(Transient)
	TObjectPtr<UEvacInteractionViewModel> StandIn;
};
