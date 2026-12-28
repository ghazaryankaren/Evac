#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Game/EvacEntrance.h"
#include "EvacHUDWidget.generated.h"

class UEvacCompassWidget;
class UEvacCrosshairWidget;
class UEvacDoneNoteWidget;
class UEvacDownOverlayWidget;
class UEvacGearViewModel;
class UEvacGearWidget;
class UEvacHitArcsWidget;
class UEvacMarkerLayerWidget;
class UEvacMarkersViewModel;
class UEvacObjectiveViewModel;
class UEvacObjectiveWidget;
class UEvacVitalsViewModel;
class UEvacVitalsWidget;
class UWidget;

/**
 * The HUD over the game. Its blocks are separate widgets, each with its own view model. This class handles what they share: the
 * draw order, the HUD scale from the settings, the entrances after the loading screen, and passing clicks that miss the screen
 * buttons on to the game.
 */
UCLASS()
class UEvacHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Sets what the player has to do, with the warning and the note about an objective just completed. */
	void SetObjective(UEvacObjectiveViewModel* InObjective);

	/** Sets what the markers point at. Null hides them. */
	void SetMarkers(UEvacMarkersViewModel* InMarkers);

	/** Sets the health of the two survivors. The player's own also drives the red of low health and the look of being down. */
	void SetVitals(UEvacVitalsViewModel* InOwn, UEvacVitalsViewModel* InTeammate);

	/** Sets what the player holds, drives and aims. */
	void SetGear(UEvacGearViewModel* InGear);

	void NoteHit(const FVector& From);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;

private:
	void OnSettingChanged();
	void OnKeysChanged();

	/** Nobody sees the HUD behind the loading screen, so the entrances wait at their start until it is gone. */
	void OnLoadingScreenChanged();

	/** Shows the teammate's health while there is a teammate. */
	void RefreshTeammate();

	/** Lets only the screen buttons take clicks. The rest of the HUD passes them on to the game. */
	void SetUpClicks();

	void RefreshPauseHint();

	void RefreshScale();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacObjectiveWidget> Objective;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacDoneNoteWidget> DoneNote;

	/** Both survivors' health. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Squad;

	/** The red of low health and of being down, below the other blocks. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacDownOverlayWidget> DownShade;

	/** The message for a downed player, above the other blocks. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacDownOverlayWidget> Down;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacCompassWidget> Compass;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacVitalsWidget> OwnVitals;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacVitalsWidget> TeammateVitals;

	/** "Esc  Pause" at the top right, for the keyboard only. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PauseHint;

	/** The weapons, the vehicle's dials and the screen buttons. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacGearWidget> Gear;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacCrosshairWidget> Crosshair;

	/** Keeps the markers clear of the other blocks. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacMarkerLayerWidget> MarkerLayer;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEvacHitArcsWidget> HitArcs;

	/** At or below this health, the health block and the edge of the screen turn red. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	int32 LowHealth = 30;

	UPROPERTY(Transient)
	TObjectPtr<UEvacVitalsViewModel> TeammateVitalsModel;

	FEvacEntrance SquadEntrance;

	float ShownScale = 1.f;
};
