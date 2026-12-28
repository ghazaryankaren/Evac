#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EvacInteractionSubsystem.generated.h"

class UEvacInteractableComponent;
class UObject;

/**
 * Registry of the interactables in a world. Focus selection walks this list instead of using overlaps: a level has only a few
 * dozen interactables, and this way they need no collision.
 */
UCLASS()
class UEvacInteractionSubsystem final : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Null without a world. */
	static UEvacInteractionSubsystem* Get(const UObject* WorldContext);

	/** Entries may already be stale. */
	const TArray<TWeakObjectPtr<UEvacInteractableComponent>>& GetInteractables() const
	{
		return Interactables;
	}

	/** An interactable registers itself in BeginPlay and unregisters in EndPlay. */
	void Register(UEvacInteractableComponent* Interactable);
	void Unregister(UEvacInteractableComponent* Interactable);

private:
	TArray<TWeakObjectPtr<UEvacInteractableComponent>> Interactables;
};
