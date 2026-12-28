#include "Combat/EvacHealthRegenComponent.h"

#include "AbilitySystemComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Combat/EvacHealthRegenEffect.h"
#include "Engine/World.h"
#include "EvacGameplayTags.h"
#include "TimerManager.h"

void UEvacHealthRegenComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(RecentlyHurtTimerHandle);
	Super::EndPlay(EndPlayReason);
}

AEvacSurvivorCharacter* UEvacHealthRegenComponent::GetOwningSurvivor() const
{
	return CastChecked<AEvacSurvivorCharacter>(GetOwner());
}

void UEvacHealthRegenComponent::Start()
{
	const AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	if (!Survivor->HasAuthority())
	{
		return;
	}
	if (RegenHandle.IsValid())
	{
		Survivor->GetAbilitySystemComponent()->RemoveActiveGameplayEffect(RegenHandle);
		RegenHandle.Invalidate();
	}
	if (const UEvacSurvivorDefinition* Definition = Survivor->GetSurvivor(); IsValid(Definition))
	{
		RegenHandle = UEvacHealthRegenEffect::Start(Survivor->GetAbilitySystemComponent(),
			UEvacHealthRegenEffect::GetAmountPerSecond(Definition->MaxHealth, Definition->HealthRegenPercent));
	}
}

void UEvacHealthRegenComponent::RestartIfRunning()
{
	if (RegenHandle.IsValid())
	{
		// The running effect still has the previous survivor's numbers.
		Start();
	}
}

void UEvacHealthRegenComponent::Pause()
{
	const UEvacSurvivorDefinition* Definition = GetOwningSurvivor()->GetSurvivor();
	if (!IsValid(Definition) || Definition->HealthRegenDelay <= 0.f || !RegenHandle.IsValid())
	{
		return;
	}
	GetOwningSurvivor()->GetAbilitySystemComponent()->SetLooseGameplayTagCount(UE::Evac::GameplayTags::State_RecentlyHurt, 1);
	const FTimerDelegate CalmDownDelegate = FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		GetOwningSurvivor()->GetAbilitySystemComponent()->SetLooseGameplayTagCount(UE::Evac::GameplayTags::State_RecentlyHurt, 0);
	});
	GetWorld()->GetTimerManager().SetTimer(RecentlyHurtTimerHandle, CalmDownDelegate, Definition->HealthRegenDelay, /*InbLoop=*/false);
}
