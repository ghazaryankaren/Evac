#include "Combat/EvacHealthRegenEffect.h"

#include "AbilitySystemComponent.h"
#include "Combat/EvacHealthSet.h"
#include "Evac.h"
#include "EvacGameplayTags.h"
#include "GameFramework/Actor.h"
#include "GameplayEffectComponents/TargetTagRequirementsGameplayEffectComponent.h"

UEvacHealthRegenEffect::UEvacHealthRegenEffect()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;
	Period = 1.f;
	bExecutePeriodicEffectOnApplication = false;

	FGameplayModifierInfo Heal;
	Heal.Attribute = UEvacHealthSet::GetHealthAttribute();
	Heal.ModifierOp = EGameplayModOp::Additive;
	FSetByCallerFloat Amount;
	Amount.DataTag = UE::Evac::GameplayTags::SetByCaller_Regen;
	Heal.ModifierMagnitude = FGameplayEffectModifierMagnitude(Amount);
	Modifiers.Add(Heal);

	UTargetTagRequirementsGameplayEffectComponent* Requirements =
		CreateDefaultSubobject<UTargetTagRequirementsGameplayEffectComponent>(TEXT("Requirements"));
	Requirements->OngoingTagRequirements.IgnoreTags.AddTag(UE::Evac::GameplayTags::State_Dead);
	Requirements->OngoingTagRequirements.IgnoreTags.AddTag(UE::Evac::GameplayTags::State_RecentlyHurt);
	GEComponents.Add(Requirements);
}

FActiveGameplayEffectHandle UEvacHealthRegenEffect::Start(UAbilitySystemComponent* Abilities, const float AmountPerSecond)
{
	if (!IsValid(Abilities) || AmountPerSecond <= 0.f)
	{
		return FActiveGameplayEffectHandle();
	}
	const FGameplayEffectSpecHandle Spec = Abilities->MakeOutgoingSpec(StaticClass(), /*Level=*/1.f, Abilities->MakeEffectContext());
	if (!Spec.IsValid())
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: no effect to heal by, health does not come back (%.1f per second)"),
			*GetNameSafe(Abilities->GetOwner()), AmountPerSecond);
		return FActiveGameplayEffectHandle();
	}
	Spec.Data->SetSetByCallerMagnitude(UE::Evac::GameplayTags::SetByCaller_Regen, AmountPerSecond);
	return Abilities->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
}
