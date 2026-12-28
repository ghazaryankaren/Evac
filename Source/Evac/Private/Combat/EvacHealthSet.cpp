#include "Combat/EvacHealthSet.h"

#include "GameplayEffect.h"
#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"

UEvacHealthSet::UEvacHealthSet()
{
	// Used until the character's data sets its own value.
	constexpr float DefaultHealth = 100.f;
	InitHealth(DefaultHealth);
	InitMaxHealth(DefaultHealth);
	InitDamage(0.f);
}

void UEvacHealthSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UEvacHealthSet, Health);
	DOREPLIFETIME(UEvacHealthSet, MaxHealth);
}

float UEvacHealthSet::GetHealthAfterDamage(const float CurrentHealth, const float DamageTaken, const float FullHealth)
{
	return FMath::Clamp(CurrentHealth - FMath::Max(DamageTaken, 0.f), 0.f, FMath::Max(FullHealth, 0.f));
}

void UEvacHealthSet::ResetHealth()
{
	SetHealth(GetMaxHealth());
	bOutOfHealth = false;
}

void UEvacHealthSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetMaxHealthAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.f);
	}
}

void UEvacHealthSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);

	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
}

void UEvacHealthSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute != GetDamageAttribute())
	{
		return;
	}
	const float Incoming = GetDamage();
	SetDamage(0.f);
	if (Incoming <= 0.f || bOutOfHealth)
	{
		return;
	}

	SetHealth(GetHealthAfterDamage(GetHealth(), Incoming, GetMaxHealth()));
	OnDamaged.Broadcast(Data.EffectSpec, Incoming);
	if (GetHealth() <= 0.f)
	{
		bOutOfHealth = true;
		OnOutOfHealth.Broadcast(Data.EffectSpec);
	}
}

void UEvacHealthSet::OnRep_Health(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UEvacHealthSet, Health, OldValue);
}

void UEvacHealthSet::OnRep_MaxHealth(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UEvacHealthSet, MaxHealth, OldValue);
}
