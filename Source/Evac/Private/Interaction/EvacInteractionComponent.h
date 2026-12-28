#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvacInteractionComponent.generated.h"

class AEvacSurvivorCharacter;
class UEvacInteractableComponent;
class UEvacInteractionViewModel;
class UGameplayAbility;
struct FAbilityEndedData;

/** Decides when a prompt hidden by a single press may come back. Kept apart from the component so that it can be tested alone. */
struct FEvacPressWait
{
	struct FSituation
	{
		/** The walk to the target or its finish animation is still running on this machine. */
		bool bBusy = false;

		/** This machine is the server, so there is no answer to wait for. */
		bool bServer = false;

		bool bThingLeft = true;

		/** Time since anything from the press last ran on this machine. */
		float IdleSeconds = 0.f;

		/** Round trip. */
		float PingSeconds = 0.f;
	};

	/** No answer for a little over two round trips after the press means that the server refused it. */
	static bool IsOver(const FSituation& Now);
};

/**
 * Picks the interactable that the local player looks at, drives the prompt and starts the ability, which does the actual
 * interaction. After a single press nothing is offered until the walk to the target and its animation are over. Active only while
 * the player on this machine controls the survivor; the bot and the server start and stop an interaction without that.
 */
UCLASS()
class UEvacInteractionComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvacInteractionComponent();

	/** Always null for anyone but the local player. */
	UEvacInteractableComponent* GetFocused() const
	{
		return Focused.Get();
	}

	/** Returns the target of a single press in progress. Nothing is in focus during that time. */
	UEvacInteractableComponent* GetPressed() const
	{
		return Pressed.Get();
	}

	UEvacInteractionViewModel* GetViewModel() const
	{
		return ViewModel;
	}

	/** Starts interacting with whatever is in focus. In a vehicle, gets out instead. */
	void StartInteract();

	/** Starts interacting with the target. The bot names what it wants instead of looking for a focus. Null does nothing. */
	void StartInteractWith(UEvacInteractableComponent* Target);

	/** Cancels a hold in progress. */
	void StopInteract();

	/** Local player only. Duration is the time left in the hold. ShareDone, 0 to 1, is where the bar starts. */
	void BeginHoldProgress(const float Duration, const float ShareDone = 0.f);

	void EndHoldProgress();

	/** For a hold that is done while its animation plays on. No prompt is shown until EndHoldProgress. */
	void CompleteHoldProgress();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Deactivate() override;
	virtual void TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Broadcast for the local player when GetFocused or GetPressed changes. */
	FSimpleMulticastDelegate OnFocusChanged;

private:
	void SetFocus(UEvacInteractableComponent* NewFocused, UEvacInteractableComponent* NewPressed);
	void UpdateFocus();
	void UpdateViewModel();

	/** Shows only the reason, without a key, because the button does nothing here. */
	void ShowRefusal(const FText& Refusal);

	/** Shows the fuel level while the vehicle's fuel cap is in focus. */
	void UpdateFuelBar();

	/** Tells the server about the locked vehicle whose door has just refused the player, which advances the objectives. */
	void ReportLockedVehicle(const UEvacInteractableComponent* Refused);

	void OnAbilityEnded(const FAbilityEndedData& Ended);
	void EndPress();

	/** Returns whether the character is still busy with an interaction, including the wait for the server's answer to a press. */
	bool TrackPress();

	void OnAbilityActivated(UGameplayAbility* Ability);

	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (ClampMin = "0", ClampMax = "90", Units = "deg"))
	float MaxAimAngle = 40.f;

	/** Another target takes the focus only when it is this much closer to the camera direction. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (ClampMin = "0", Units = "deg"))
	float SwitchAngleThreshold = 8.f;

	/** Applies only to picking the target. The prompt follows the picked target on screen every frame. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (ClampMin = "0", Units = "s"))
	float SelectionInterval = 0.1f;

	UPROPERTY(Transient)
	TObjectPtr<AEvacSurvivorCharacter> Character;

	/**
	 * Instanced, or a Blueprint character would copy the pointer from its defaults and all characters would share one view model.
	 */
	UPROPERTY(Transient, Instanced)
	TObjectPtr<UEvacInteractionViewModel> ViewModel;

	TWeakObjectPtr<UEvacInteractableComponent> Focused;

	/** May be destroyed before the press is over. */
	TWeakObjectPtr<UEvacInteractableComponent> Pressed;

	bool bPressed = false;

	/** World time since when nothing from the press has been running here, s. Below 0 while something still is. */
	double PressIdleSince = -1.0;

	float TimeToNextSelection = 0.f;
	bool bHolding = false;
	bool bHoldDone = false;

	/** Reported only once, because the objectives remember the event. */
	bool bToldVehicleLocked = false;

	/** World time, s. */
	float HoldStartTime = 0.f;

	float HoldDuration = 0.f;
	float HoldShareBefore = 0.f;
};
