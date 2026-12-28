#include "Objectives/EvacObjectiveList.h"

#include "Engine/World.h"
#include "Evac.h"
#include "EvacGameState.h"
#include "Objectives/EvacObjectiveSet.h"

AEvacObjectiveList::AEvacObjectiveList()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AEvacObjectiveList::BeginPlay()
{
	Super::BeginPlay();
	if (!IsValid(Objectives))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s has no Objectives: the map shows none."), *GetName());
	}
	if (HasAuthority())
	{
		if (AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>())
		{
			GameState->SetObjectiveSet(Objectives);
		}
	}
}
