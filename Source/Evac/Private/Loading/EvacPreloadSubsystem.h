#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "EvacPreloadSubsystem.generated.h"

struct FStreamableHandle;

/**
 * At game start, loads in the background everything that the settings (Evac UI, Evac Audio, Evac Effects) reference: the designed
 * widgets and the shared sounds, which no map references, and the combat particle systems. The code that shows or plays them then
 * never blocks the game thread to load them. Keeps them in memory for as long as the game runs, and asks the engine to compile
 * the pipeline states of the particle systems as soon as they are loaded.
 */
UCLASS()
class UEvacPreloadSubsystem final : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UEvacPreloadSubsystem* Get(const UObject* WorldContext);

	/** Runs the delegate as soon as everything is loaded. Runs it at once if it already is, or without the subsystem. */
	static void CallWhenLoaded(const UObject* WorldContext, const FSimpleDelegate& Delegate);

private:
	void OnLoaded();

	TSharedPtr<FStreamableHandle> Handle;

	/** Callers waiting for the load to finish, in the order they asked. */
	TArray<FSimpleDelegate> Waiting;
};
