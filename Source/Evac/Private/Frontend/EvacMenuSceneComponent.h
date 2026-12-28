#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvacMenuSceneComponent.generated.h"

class ACameraActor;
class APlayerController;
class ULightComponent;

/** Who has picked a lobby survivor, from this player's point of view. */
enum class EEvacSurvivorPick : uint8
{
	Free,
	Teammate,
	Mine
};

/**
 * Runs the scene behind the main menu and the lobby. Lives on the HUD of both maps.
 *
 * The scene is a sublevel, so its actors can arrive after the HUD. After each request the component keeps looking for the missing
 * ones for a while. Without a scene the view stays where it was.
 */
UCLASS(ClassGroup = (Evac))
class UEvacMenuSceneComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvacMenuSceneComponent();

	/** Switches the view to the scene camera with this tag. The first switch is a cut, later ones blend over BlendTime. */
	void ViewCamera(const FName Tag);

	/** Returns the brightness of a survivor's lobby light for this pick, as a multiplier of SurvivorLightFull. */
	static float GetPickShare(const EEvacSurvivorPick Pick);

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	APlayerController* GetPlayer() const;

	/** Finds the cameras, the survivors' lights and the beacon by tag. Cameras and the beacon that are already known are kept. */
	void FindSceneActors();

	/** Stores the light if its tag marks it as the beacon or a survivor's light. */
	void AddTaggedLight(ULightComponent* Light, const FName Tag);

	/** Switches to the wanted camera if it exists and the view is not already on it or blending to it. */
	void ApplyCamera();

	void OnLobbyChanged();

	/** Sets WantedShares from the picks. bPicksChanged stays set until the lobby, the lights and the player's own state are there. */
	void ReadPicks();

	/** Fades the survivors' lights to match the picks. In the main menu the lights keep the intensity set in the scene. */
	void UpdatePickLights(const float DeltaTime);

	void UpdateBeacon();

	/** Blend time between two cameras, s. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Menu Scene", meta = (ClampMin = "0.0", Units = "s"))
	float BlendTime = 0.8f;

	/** Intensity of a survivor's light when GetPickShare is 1. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Menu Scene", meta = (ClampMin = "0.0"))
	float SurvivorLightFull = 5000.f;

	/** Time a survivor's light takes to go from free to picked by this player, s. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Menu Scene", meta = (ClampMin = "0.01", Units = "s"))
	float PickFadeTime = 0.3f;

	/** Length of one beacon blink, s, and the fraction of its intensity it dims to. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Menu Scene", meta = (ClampMin = "0.1", Units = "s"))
	float BeaconPeriod = 2.4f;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Menu Scene", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BeaconLow = 0.25f;

	/** Tag of the camera that the top screen asked for. */
	FName WantedCamera;

	/** A scene camera is in view, so the next switch blends. */
	bool bSceneInView = false;

	/** Time left to look for missing actors, and time until the next look, s. */
	float SearchLeft = 0.f;
	float NextSearch = 0.f;

	/** Keyed by the actor tag that a screen names. */
	TMap<FName, TWeakObjectPtr<ACameraActor>> Cameras;

	/**
	 * The survivors' lights, indexed like the lobby's survivor list (tags MenuSurvivorLight0 and up), their current multipliers from
	 * GetPickShare and those they fade to. WantedShares is empty in the main menu.
	 */
	TArray<TWeakObjectPtr<ULightComponent>> SurvivorLights;
	TArray<float> SurvivorShares;
	TArray<float> WantedShares;

	/** The lobby has changed or a light was found, so the next tick reads the picks. */
	bool bPicksChanged = true;

	/** The shares have been set once, so later changes fade. */
	bool bSharesSet = false;

	/** The light tagged MenuBeacon and its original intensity. */
	TWeakObjectPtr<ULightComponent> Beacon;
	float BeaconFull = 0.f;

	/** Time since the scene began, s. Drives the beacon. */
	float SceneTime = 0.f;
};
