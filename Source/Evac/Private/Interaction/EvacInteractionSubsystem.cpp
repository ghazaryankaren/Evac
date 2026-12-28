#include "Interaction/EvacInteractionSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Interaction/EvacInteractableComponent.h"

UEvacInteractionSubsystem* UEvacInteractionSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
	return UWorld::GetSubsystem<UEvacInteractionSubsystem>(World);
}

void UEvacInteractionSubsystem::Register(UEvacInteractableComponent* Interactable)
{
	if (IsValid(Interactable))
	{
		Interactables.AddUnique(Interactable);
	}
}

void UEvacInteractionSubsystem::Unregister(UEvacInteractableComponent* Interactable)
{
	Interactables.Remove(Interactable);
}
