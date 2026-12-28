#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "EvacDamageEffect.generated.h"

/** A single instant hit that goes through UEvacDamageExecution. Holds no numbers: those come from the weapon data. */
UCLASS()
class UEvacDamageEffect final : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UEvacDamageEffect();
};
