#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "EvacHealthSet.generated.h"

struct FGameplayEffectSpec;

#define UE_EVAC_ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

/** Broadcast only on the server when a hit takes health. The spec carries the attacker and the hit. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnDamagedDelegate, const FGameplayEffectSpec& /*Spec*/, float /*Damage*/);

/** Broadcast only on the server when a hit takes the last of the health. Fires once until the health is reset. */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnOutOfHealthDelegate, const FGameplayEffectSpec& /*Spec*/);

/**
 * Health of any character that can be damaged. It lives in the character's ability system, so the body keeps its health no matter
 * who controls it.
 *
 * Damage comes in through the Damage attribute, which only the damage effect writes, and is turned into lost health here on the
 * server, so every kind of damage ends up in one place.
 */
UCLASS()
class UEvacHealthSet final : public UAttributeSet
{
	GENERATED_BODY()

public:
	UEvacHealthSet();

	UE_EVAC_ATTRIBUTE_ACCESSORS(UEvacHealthSet, Health)
	UE_EVAC_ATTRIBUTE_ACCESSORS(UEvacHealthSet, MaxHealth)
	UE_EVAC_ATTRIBUTE_ACCESSORS(UEvacHealthSet, Damage)

	/** The result is between 0 and FullHealth. DamageTaken below 0 counts as 0. */
	static float GetHealthAfterDamage(const float CurrentHealth, const float DamageTaken, const float FullHealth);

	/** Server only. Restores full health and lets OnOutOfHealth fire again. */
	void ResetHealth();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

	/** Clamps the base value too: regeneration adds to it every second and must not silently push it past the maximum. */
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	/** Mutable so that listeners can bind through a const set, the only kind the ability system returns. */
	mutable FOnDamagedDelegate OnDamaged;
	mutable FOnOutOfHealthDelegate OnOutOfHealth;

private:
	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldValue);

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Health, Category = "Evac|Health", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Health;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxHealth, Category = "Evac|Health", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData MaxHealth;

	/** Incoming damage of one hit. Not replicated, because only the server uses it. */
	UPROPERTY(BlueprintReadOnly, Category = "Evac|Health", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Damage;

	bool bOutOfHealth = false;
};
