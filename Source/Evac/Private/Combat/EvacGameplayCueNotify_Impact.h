#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "EvacGameplayCueNotify_Impact.generated.h"

class AActor;
class UNiagaraSystem;
class USoundBase;

/**
 * A melee hit landing, shown on every machine. The melee ability triggers it on the server for each target the swing hits, and
 * the server sends it to everyone.
 */
UCLASS()
class UEvacGameplayCueNotify_Impact : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	static FGameplayCueParameters MakeParameters(AActor* Attacker, const FHitResult& Hit);

	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

private:
	/** A random one plays, so that the hits of a combo do not all sound the same. */
	UPROPERTY(EditDefaultsOnly, Category = "Impact")
	TArray<TObjectPtr<USoundBase>> Sounds;

	UPROPERTY(EditDefaultsOnly, Category = "Impact")
	TObjectPtr<UNiagaraSystem> Effect;
};
