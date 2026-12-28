#include "Combat/EvacDamageExecution.h"

#include "AbilitySystemComponent.h"
#include "AI/EvacEnemyDefinition.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacEnemyCharacter.h"
#include "Combat/EvacDamageLibrary.h"
#include "Combat/EvacHealthSet.h"
#include "EvacGameplayTags.h"

float UEvacDamageExecution::CalculateDamage(const float HitDamage, const FEvacHitConditions& Conditions)
{
	if (Conditions.bTargetInvulnerable)
	{
		return 0.f;
	}
	const float Share = Conditions.bSameTeam ? FMath::Clamp(Conditions.OwnSideShare, 0.f, 1.f) : 1.f;
	return FMath::Max(HitDamage, 0.f) * Share * FMath::Max(Conditions.UnawareMultiplier, 1.f);
}

void UEvacDamageExecution::Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	const FGameplayEffectSpec& Spec = ExecutionParams.GetOwningSpec();
	const float HitDamage = Spec.GetSetByCallerMagnitude(UE::Evac::GameplayTags::SetByCaller_Damage,
		/*WarnIfNotFound=*/false, /*DefaultIfNotFound=*/0.f);

	const UAbilitySystemComponent* SourceSystem = ExecutionParams.GetSourceAbilitySystemComponent();
	const UAbilitySystemComponent* TargetSystem = ExecutionParams.GetTargetAbilitySystemComponent();
	EEvacTeam SourceTeam = EEvacTeam::Survivors;
	EEvacTeam TargetTeam = EEvacTeam::Survivors;
	FEvacHitConditions Conditions;
	Conditions.bSameTeam = IsValid(SourceSystem)
		&& IsValid(TargetSystem)
		&& UEvacDamageLibrary::TryGetTeam(SourceSystem->GetAvatarActor(), SourceTeam)
		&& UEvacDamageLibrary::TryGetTeam(TargetSystem->GetAvatarActor(), TargetTeam)
		&& SourceTeam == TargetTeam;

	// At the start of a dodge, hits do no damage.
	Conditions.bTargetInvulnerable = IsValid(TargetSystem)
		&& TargetSystem->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Invulnerable);
	// An enemy that has not noticed anyone takes extra damage from the first hit. The hit itself alerts it.
	if (IsValid(TargetSystem) && TargetSystem->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Unaware))
	{
		const AEvacEnemyCharacter* Victim = Cast<AEvacEnemyCharacter>(TargetSystem->GetAvatarActor());
		const UEvacEnemyDefinition* Enemy = IsValid(Victim) ? Victim->GetEnemyDefinition() : nullptr;
		Conditions.UnawareMultiplier = IsValid(Enemy) ? Enemy->UnawareDamageMultiplier : 1.f;
	}
	Conditions.OwnSideShare = Spec.GetSetByCallerMagnitude(UE::Evac::GameplayTags::SetByCaller_OwnSideShare,
		/*WarnIfNotFound=*/false, /*DefaultIfNotFound=*/0.f);
	const float Damage = CalculateDamage(HitDamage, Conditions);
	if (Damage > 0.f)
	{
		OutExecutionOutput.AddOutputModifier(
			FGameplayModifierEvaluatedData(UEvacHealthSet::GetDamageAttribute(), EGameplayModOp::Additive, Damage));
	}
}
