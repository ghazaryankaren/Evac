#include "Combat/EvacDamageLibrary.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Characters/EvacCharacter.h"
#include "Combat/EvacDamageEffect.h"
#include "Combat/EvacHealthSet.h"
#include "Engine/World.h"
#include "Evac.h"
#include "EvacGameplayTags.h"
#include "EvacGameState.h"

bool UEvacDamageLibrary::TryGetTeam(const AActor* InActor, EEvacTeam& OutTeam)
{
	const AEvacCharacter* Character = Cast<AEvacCharacter>(InActor);
	if (!IsValid(Character))
	{
		return false;
	}
	OutTeam = Character->GetTeam();
	return true;
}

bool UEvacDamageLibrary::ApplyDamage(AActor* Source, AActor* Target, float Damage, const FHitResult& Hit, float OwnSideShare /*= 0.f*/,
	FGameplayTag Kind /*= FGameplayTag()*/)
{
	if (!IsValid(Target))
	{
		return false;
	}
	UAbilitySystemComponent* TargetSystem = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
	if (!IsValid(TargetSystem) || !TargetSystem->IsOwnerActorAuthoritative() || Damage <= 0.f)
	{
		return false;
	}
	// Nobody takes damage once the match is over: a hit already on its way must not change the results.
	const AEvacGameState* GameState = IsValid(Target->GetWorld()) ? Target->GetWorld()->GetGameState<AEvacGameState>() : nullptr;
	if (IsValid(GameState) && GameState->IsMatchOver())
	{
		return false;
	}
	// Nobody can be hit inside the helicopter's closed cabin.
	const AEvacCharacter* Character = Cast<AEvacCharacter>(Target);
	if (IsValid(Character) && Character->IsInClosedCabin())
	{
		return false;
	}
	// The attacker's ability system makes the spec, so the damage rule can see who hit. If the attacker has none, the target's is
	// used.
	UAbilitySystemComponent* SourceSystem = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Source);
	UAbilitySystemComponent* Maker = IsValid(SourceSystem) ? SourceSystem : TargetSystem;

	FGameplayEffectContextHandle Context = Maker->MakeEffectContext();
	Context.AddInstigator(Source, Source);
	if (Hit.bBlockingHit || IsValid(Hit.GetActor()))
	{
		Context.AddHitResult(Hit, /*bReset=*/true);
	}
	const FGameplayEffectSpecHandle Spec = Maker->MakeOutgoingSpec(UEvacDamageEffect::StaticClass(), 1.f, Context);
	if (!Spec.IsValid())
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: no damage effect could be made for a hit of %.1f by %s, it hurts nobody"),
			*GetNameSafe(Target), Damage, *GetNameSafe(Source));
		return false;
	}
	Spec.Data->SetSetByCallerMagnitude(UE::Evac::GameplayTags::SetByCaller_Damage, Damage);
	Spec.Data->SetSetByCallerMagnitude(UE::Evac::GameplayTags::SetByCaller_OwnSideShare, OwnSideShare);
	Spec.Data->AddDynamicAssetTag(Kind);
	const float HealthBefore = TargetSystem->GetNumericAttribute(UEvacHealthSet::GetHealthAttribute());
	Maker->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), TargetSystem);
	const float Lost = HealthBefore - TargetSystem->GetNumericAttribute(UEvacHealthSet::GetHealthAttribute());
	UE_LOG(LogEvac, Verbose, TEXT("%s: a hit of %.1f by %s took %.1f"), *Target->GetName(), Damage, *GetNameSafe(Source), Lost);
	return Lost > 0.f;
}
