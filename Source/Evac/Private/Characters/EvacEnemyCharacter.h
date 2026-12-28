#pragma once

#include "CoreMinimal.h"
#include "Characters/EvacCharacter.h"
#include "EvacEnemyCharacter.generated.h"

class UEvacEnemyDefinition;

/** One of the mercenaries who hold the district. The level places some, and the waves at the hold point bring more. */
UCLASS()
class AEvacEnemyCharacter : public AEvacCharacter
{
	GENERATED_BODY()

public:
	explicit AEvacEnemyCharacter(const FObjectInitializer& ObjectInitializer);

	/** Returns every enemy in play, living or dead. */
	static TArray<AEvacEnemyCharacter*> FindAll(const UObject* WorldContext);

	virtual void PostInitializeComponents() override;

	virtual const UEvacAIDefinition* GetAIDefinition() const override;

	const UEvacEnemyDefinition* GetEnemyDefinition() const
	{
		return EnemyDefinition;
	}

	/** Server only, before the enemy finishes spawning. */
	void SetEnemyDefinition(const UEvacEnemyDefinition* Definition)
	{
		EnemyDefinition = Definition;
	}

protected:
	virtual void ApplyRoleDefinition() override;
	virtual void NotifyGoingDown() override;
	virtual void NotifyDied(AActor* Killer) override;
	virtual void GoDown(UAnimInstance* BodyAnimation, UAnimMontage* DeathMontage) override;
	virtual void Landed(const FHitResult& Hit) override;

private:
	/** Runs on every machine once the dead body lies still. Shuts everything on it down, and the server stops replicating it. */
	void OnLyingStill();

	/** Set by the level or by the wave. An enemy without one just stands there. */
	UPROPERTY(EditAnywhere, Category = "Evac|Enemy")
	TObjectPtr<const UEvacEnemyDefinition> EnemyDefinition;
};
