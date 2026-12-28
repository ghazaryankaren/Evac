#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacGameplayAbility.h"
#include "EvacGameplayAbility_Reload.generated.h"

/**
 * The shooter predicts the reload, so the ammo counter fills immediately; the server fills its own magazine, and its value wins.
 * The weapon cannot fire while reloading. Switching weapons interrupts the reload and leaves the magazine as it was.
 */
UCLASS()
class UEvacGameplayAbility_Reload final : public UEvacGameplayAbility
{
	GENERATED_BODY()

public:
	UEvacGameplayAbility_Reload();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
		FGameplayTagContainer* OptionalRelevantTags) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled) override;

	/**
	 * How far short of its full time a reload may be on the server when the shooter reports it finished. The one-way latency
	 * delays both the server's clock and the report, so this only has to cover jitter.
	 */
	static constexpr float LateTolerance = 0.3f;

private:
	UFUNCTION()
	void OnReloaded();

	/** Another animation took over the slot, so the reload is lost. */
	UFUNCTION()
	void OnMontageCut();

	/** Once per reload. */
	void Refill();

	/** World time when the reload started on this machine. */
	float StartTime = 0.f;

	float ReloadTime = 0.f;
	bool bRefilled = false;
};
