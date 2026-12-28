#pragma once

#include "CoreMinimal.h"
#include "ActiveGameplayEffectHandle.h"
#include "GameplayEffect.h"
#include "EvacHealthRegenEffect.generated.h"

class UAbilitySystemComponent;

/**
 * Infinite effect that adds health once a second; the server sets the amount from the survivor's data. It is paused while the
 * survivor is down or was hit recently (ignored tags).
 */
UCLASS()
class UEvacHealthRegenEffect final : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UEvacHealthRegenEffect();

	/** Server only. Returns an invalid handle if nothing was started, for example with an amount of 0. */
	static FActiveGameplayEffectHandle Start(UAbilitySystemComponent* Abilities, const float AmountPerSecond);

	/** Percent is the share of MaxHealth restored per second, 0 to 100. */
	static float GetAmountPerSecond(const float MaxHealth, const float Percent)
	{
		return FMath::Max(0.f, MaxHealth) * FMath::Max(0.f, Percent) / 100.f;
	}
};
