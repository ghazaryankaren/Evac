#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EvacCharacterSubsystem.generated.h"

class AEvacCharacter;
class AEvacEnemyCharacter;
class AEvacSurvivorCharacter;
class UObject;

/** The characters in play on this machine, both alive and dead, in the order they appeared. */
UCLASS()
class UEvacCharacterSubsystem final : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Null without a world. */
	static UEvacCharacterSubsystem* Get(const UObject* WorldContext);

	/** Does nothing for null or for a character that is already registered. */
	void Register(AEvacCharacter* Character);
	void Unregister(AEvacCharacter* Character);

	TArray<AEvacCharacter*> GetAll() const;

	/** The players and the bots. */
	TArray<AEvacSurvivorCharacter*> GetSurvivors() const;

	TArray<AEvacEnemyCharacter*> GetEnemies() const;

	/**
	 * Broadcast when a survivor enters or leaves play. On a client, one that has just entered has received nothing from the
	 * server yet.
	 */
	FSimpleMulticastDelegate OnSurvivorsChanged;

private:
	template <typename T>
	TArray<T*> FindAll() const
	{
		TArray<T*> Found;
		for (const TWeakObjectPtr<AEvacCharacter>& Entry : Characters)
		{
			if (T* Character = Cast<T>(Entry.Get()); IsValid(Character))
			{
				Found.Add(Character);
			}
		}
		return Found;
	}

	TArray<TWeakObjectPtr<AEvacCharacter>> Characters;
};
