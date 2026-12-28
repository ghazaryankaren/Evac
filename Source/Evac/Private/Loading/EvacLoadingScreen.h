#pragma once

#include "CoreMinimal.h"
#include "Loading/EvacLoadingStyle.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "EvacLoadingScreen.generated.h"

enum class EEvacLoadingWait : uint8;
class FEvacContinueWatch;
class SWidget;
class UGameViewportClient;
class UObject;
class UWorld;
struct FEvacLoadingProgress;

/**
 * Covers every map change until the new map can be shown: its levels, the player's survivor and the textures near the camera have
 * loaded. On the way into the game it is a briefing with the route, and it ends by waiting for the player.
 *
 * The same screen is drawn in two ways. During a blocking load the game thread is blocked, so the engine's movie player draws it.
 * During seamless travel, and after any load, it lies over the game's viewport.
 */
UCLASS()
class UEvacLoadingScreen final : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	/** Null if the context has no game instance. */
	static UEvacLoadingScreen* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Returns whether the screen is over the viewport now. */
	bool IsShown() const
	{
		return Screen.IsValid();
	}

	//~ Begin FTickableGameObject interface
	virtual void Tick(const float DeltaTime) override;
	virtual bool IsTickable() const override
	{
		return Screen.IsValid();
	}
	virtual bool IsTickableWhenPaused() const override
	{
		return true;
	}
	virtual UWorld* GetTickableGameObjectWorld() const override
	{
		return nullptr;
	}
	virtual TStatId GetStatId() const override
	{
		RETURN_QUICK_DECLARE_CYCLE_STAT(UEvacLoadingScreen, STATGROUP_Tickables);
	}
	//~ End FTickableGameObject interface

	/** Longest wait for the player to continue, s. The teammate may already be in the game. */
	static constexpr float MaxContinueWait = 60.f;

	/** Fires when the screen goes up over the viewport and when it has faded out. It can go up twice during one load. See IsShown. */
	FSimpleMulticastDelegate OnShownChanged;

private:
	/** A blocking load is starting: hands the screen to the engine's movie player. */
	void OnPreLoadMap(const FWorldContext& Context, const FString& MapName);

	/** Seamless travel is starting: puts the screen over the viewport. */
	void OnSeamlessTravelStart(UWorld* World, const FString& LevelName);

	/** The map has loaded: keeps the screen over the viewport until the rest has loaded too. */
	void OnMapLoaded(UWorld* World);

	/** Puts the screen over the viewport. */
	void Show();

	/** Removes the screen immediately, without a fade. */
	void Hide();

	/**
	 * Returns whether the screen ends by waiting for the player. By default only the briefing does, and only outside the editor.
	 * Automated runs of the game turn the wait off with Evac.Loading.Continue.
	 */
	bool ShouldWaitForPlayer() const;

	/**
	 * Asks the player to continue. Returns true once they do, once they have taken too long, or if this screen does not wait for
	 * them.
	 */
	bool IsToldToContinue(const float DeltaTime);

	/**
	 * Counts the time of this frame as a wait for Wait and returns how much of the wait is over, 0 to 1. The compilation and the time
	 * to settle after it are counted separately: each goes from 0 to 1.
	 */
	float NoteWait(const EEvacLoadingWait Wait, const float Step);

	/** Picks the screen for the map about to load. */
	void SetDestination(const FString& Map);

	/** Returns the game's UI scale for its viewport, which the movie player does not know by itself. */
	float GetViewportScale(const FString& MapName) const;

	TSharedRef<SWidget> MakeScreen() const;

	/** The screen over the viewport, the viewport it is on, and its opacity. */
	TSharedPtr<SWidget> Screen;
	TWeakObjectPtr<UGameViewportClient> ShownOn;
	float Opacity = 1.f;

	/** The map has loaded, though maybe not everything in it. */
	bool bMapLoaded = false;

	/** See FEvacLoadingReadiness::FMoment. */
	float Waited = 0.f;
	float CompiledFor = 0.f;
	float ReadyFor = 0.f;

	/** The most pipeline states that were compiling at once since the map loaded. */
	uint32 MostCompiling = 0;

	/** How long the player has been asked to continue, s. */
	float ContinueFor = 0.f;

	/** The map being loaded. Only the game's map gets the briefing. */
	FString Destination;
	bool bBriefing = false;

	TSharedPtr<FEvacLoadingProgress> Progress;

	/** Keeps input from the game while the screen is up, and listens for the player's response at the end of a briefing. */
	TSharedPtr<FEvacContinueWatch> ContinueWatch;

	UPROPERTY(Transient)
	FEvacLoadingStyle Style;
};
