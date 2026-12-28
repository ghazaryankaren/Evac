#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/HUD.h"
#include "EvacHUD.generated.h"

class AController;
class AEvacPlayerController;
class AEvacVehicle;
class AGameModeBase;
class APlayerController;
class UCommonActivatableWidget;
class UEvacGearViewModel;
class UEvacHUDStandIn;
class UEvacHUDWidget;
class UEvacInteractionPromptWidget;
class UEvacLeanHintWidget;
class UEvacMarkersViewModel;
class UEvacObjectiveViewModel;
class UEvacPointerScreenWidget;
class UEvacPromptPresenter;
class UEvacResultsWidget;
class UEvacRootLayoutWidget;
class UEvacVitalsViewModel;
enum class EEvacMatchPhase : uint8;
struct FEvacHUDStill;
struct FEvacResultsColumn;
struct FUniqueNetIdRepl;

/** Everything a player sees over the game: the HUD, the prompt, the lean hints, the menus and the results. */
UCLASS()
class AEvacHUD final : public AHUD
{
	GENERATED_BODY()

public:
	AEvacHUD();

	/** Null for the bot, an enemy or a remote player. */
	EVAC_API static AEvacHUD* Get(const AController* Player);

	/** Ticks only during the departure, for the final fade. */
	virtual void Tick(const float DeltaSeconds) override;

	/**
	 * On the next tick, points the HUD at the survivor of the player's pawn and at the match state. By then everything replicated
	 * together with the cause has arrived. Costs nothing if neither has changed.
	 */
	void FollowSoon();

	/**
	 * Shows these values instead of the game's, whose models keep running unseen. Null gives the HUD back to the game. Only for
	 * the debug module.
	 */
	EVAC_API void SetStandIn(UEvacHUDStandIn* InStandIn);

	/** Returns the fixed values this player's widgets show instead of what they read every frame. Null while the HUD shows the game. */
	static const FEvacHUDStill* FindStill(const APlayerController* Player);

	/**
	 * Pauses the game while the pause menu or its settings are open, see CanMenuPause. Both screens call this every frame,
	 * because no event fires when somebody starts to join or gives up.
	 */
	void UpdateMenuPause();

	/** Shows where a hit on this player came from. */
	void NoteHit(const FVector& From);

	/** Briefly shows a message about the vehicle in place of the seated prompt. */
	void ShowVehicleMessage(const FText& Message);

	EVAC_API void TogglePauseMenu();
	EVAC_API void ToggleInventory();

	/**
	 * Opens the inventory a moment later. The pause screen calls this as it closes, and the menu stack has to let go of that
	 * screen first.
	 */
	void OpenInventorySoon();

	/** Opens the settings over the pause menu, opening that menu first if it is closed. */
	EVAC_API void OpenSettings();

	/**
	 * In pointer mode the cursor is visible, the camera stands still and the HUD's screen buttons take clicks. The game must ignore
	 * the mouse buttons then, or a click that misses the buttons would fire.
	 */
	void SetPointerMode(const bool bOn);

	bool IsPointerModeOn() const;

	/** Whether a menu or the results screen is open over the game. */
	bool IsMenuOpen() const;

	/** Whether the menu may pause the game: only if the player is alone with the bot and nobody is joining. */
	bool CanMenuPause() const;

	/** Returns the height of the prompt's top above the bottom of the screen, in layout units. 0 if there is no prompt. */
	float GetPromptTop() const;

	/** Opens the results screen. Seconds is the length of the match. Logs an error if the screen does not open. */
	EVAC_API void PresentResults(const TArray<FEvacResultsColumn>& Columns, const int32 Seconds);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Null only while the player is leaving the game. */
	AEvacPlayerController* GetEvacPlayer() const;

	/** Creates everything on the screen, once the widget classes are loaded. */
	void CreateWidgets();

	/** Creates the menu stack over the game. */
	void CreateLayout();

	/** Gives the widgets the stand-in's models, or the game's if there is no stand-in. */
	void ShowModels();

	void StartListening();
	void StopListening();

	/** Listens for driver changes on this vehicle instead of the previous one. Null for none. */
	void ListenToSeats(AEvacVehicle* NewVehicle);

	void OnSurvivorsChanged();
	void OnDriverChanged();
	void OnMatchPhaseChanged(const EEvacMatchPhase NewPhase);
	void OnMenuScreenChanged(UCommonActivatableWidget* Screen);

	/**
	 * The screens do not tick in a minimized window and cannot call UpdateMenuPause, but a joining guest must not have to wait
	 * for the window.
	 */
	void OnGuestPreLogin(AGameModeBase* GameMode, const FUniqueNetIdRepl& Guest, FString& ErrorMessage);

	/** See FollowSoon. */
	void FollowSurvivor();

	/** Hides the HUD for the departure and opens the results after the match. */
	void UpdateMatchEnd();

	/** Shows the results after the match. Does nothing if they are already open or the player's survivor is not there yet. */
	void ShowResults();

	/** Fades the picture to black during the departure. The results open over it. */
	void UpdateFinalFade();

	UPROPERTY(Transient)
	TObjectPtr<UEvacInteractionPromptWidget> PromptWidget;

	UPROPERTY(Transient)
	TObjectPtr<UEvacHUDWidget> HUDWidget;

	UPROPERTY(Transient)
	TObjectPtr<UEvacLeanHintWidget> LeanHints;

	UPROPERTY(Transient)
	TObjectPtr<UEvacResultsWidget> ResultsWidget;

	/** The results screen failed to open. Keeps later events from trying again and logging the same error. */
	bool bResultsFailed = false;

	bool bMenuPaused = false;

	/** The final fade has reached black. */
	bool bFinalFade = false;

	/** The vehicle that the player drives: see ListenToSeats. */
	TWeakObjectPtr<AEvacVehicle> DrivenVehicle;

	/** The menu stack over the game. */
	UPROPERTY(Transient)
	TObjectPtr<UEvacRootLayoutWidget> Layout;

	/** The pointer mode screen, while the mode is on. */
	UPROPERTY(Transient)
	TObjectPtr<UEvacPointerScreenWidget> PointerScreen;

	UPROPERTY(Transient)
	TObjectPtr<UEvacObjectiveViewModel> ObjectiveModel;

	UPROPERTY(Transient)
	TObjectPtr<UEvacMarkersViewModel> MarkersModel;

	UPROPERTY(Transient)
	TObjectPtr<UEvacVitalsViewModel> OwnVitals;

	UPROPERTY(Transient)
	TObjectPtr<UEvacVitalsViewModel> TeammateVitals;

	UPROPERTY(Transient)
	TObjectPtr<UEvacGearViewModel> Gear;

	UPROPERTY(Transient)
	TObjectPtr<UEvacPromptPresenter> PromptPresenter;

	/** Null while the HUD shows the game. */
	UPROPERTY(Transient)
	TObjectPtr<UEvacHUDStandIn> StandIn;

	/** See OpenInventorySoon. */
	FTimerHandle InventoryTimerHandle;

	/** See FollowSoon. */
	FTimerHandle FollowTimerHandle;
};
