#include "World/EvacCharacterSubsystem.h"

#include "Characters/EvacCharacter.h"
#include "Characters/EvacEnemyCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

UEvacCharacterSubsystem* UEvacCharacterSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
	return UWorld::GetSubsystem<UEvacCharacterSubsystem>(World);
}

void UEvacCharacterSubsystem::Register(AEvacCharacter* Character)
{
	if (IsValid(Character))
	{
		Characters.AddUnique(Character);
		if (Character->IsA<AEvacSurvivorCharacter>())
		{
			OnSurvivorsChanged.Broadcast();
		}
	}
}

void UEvacCharacterSubsystem::Unregister(AEvacCharacter* Character)
{
	Characters.Remove(Character);
	if (IsValid(Character) && Character->IsA<AEvacSurvivorCharacter>())
	{
		OnSurvivorsChanged.Broadcast();
	}
}

TArray<AEvacCharacter*> UEvacCharacterSubsystem::GetAll() const
{
	return FindAll<AEvacCharacter>();
}

TArray<AEvacSurvivorCharacter*> UEvacCharacterSubsystem::GetSurvivors() const
{
	return FindAll<AEvacSurvivorCharacter>();
}

TArray<AEvacEnemyCharacter*> UEvacCharacterSubsystem::GetEnemies() const
{
	return FindAll<AEvacEnemyCharacter>();
}
