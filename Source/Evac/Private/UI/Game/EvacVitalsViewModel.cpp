#include "UI/Game/EvacVitalsViewModel.h"

#include "AbilitySystemComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Combat/EvacHealthSet.h"
#include "Engine/Texture2D.h"
#include "Interaction/EvacInteractableComponent.h"

void UEvacVitalsViewModel::Follow(AEvacSurvivorCharacter* NewSurvivor)
{
	if (IsValid(NewSurvivor) && Survivor == NewSurvivor)
	{
		return;
	}
	Unfollow();
	Survivor = NewSurvivor;
	if (IsValid(NewSurvivor))
	{
		NewSurvivor->OnDownChanged.AddUObject(this, &UEvacVitalsViewModel::OnVitalsChanged);
		NewSurvivor->OnSurvivorChanged.AddUObject(this, &UEvacVitalsViewModel::OnVitalsChanged);
		NewSurvivor->GetReviveSpot()->OnUserChanged.AddUObject(this, &UEvacVitalsViewModel::OnVitalsChanged);
		UAbilitySystemComponent* AbilitySystem = NewSurvivor->GetAbilitySystemComponent();
		AbilitySystem->GetGameplayAttributeValueChangeDelegate(UEvacHealthSet::GetHealthAttribute())
			.AddUObject(this, &UEvacVitalsViewModel::OnHealthChanged);
		AbilitySystem->GetGameplayAttributeValueChangeDelegate(UEvacHealthSet::GetMaxHealthAttribute())
			.AddUObject(this, &UEvacVitalsViewModel::OnHealthChanged);
	}
	Refresh();
}

void UEvacVitalsViewModel::Unfollow()
{
	AEvacSurvivorCharacter* Followed = Survivor.Get();
	Survivor.Reset();
	if (!IsValid(Followed))
	{
		return;
	}
	Followed->OnDownChanged.RemoveAll(this);
	Followed->OnSurvivorChanged.RemoveAll(this);
	Followed->GetReviveSpot()->OnUserChanged.RemoveAll(this);
	UAbilitySystemComponent* AbilitySystem = Followed->GetAbilitySystemComponent();
	AbilitySystem->GetGameplayAttributeValueChangeDelegate(UEvacHealthSet::GetHealthAttribute()).RemoveAll(this);
	AbilitySystem->GetGameplayAttributeValueChangeDelegate(UEvacHealthSet::GetMaxHealthAttribute()).RemoveAll(this);
}

void UEvacVitalsViewModel::Refresh()
{
	const AEvacSurvivorCharacter* Followed = Survivor.Get();
	if (!IsValid(Followed))
	{
		SetPresent(false);
		return;
	}
	const UEvacHealthSet* HealthSet = Followed->GetHealthSet();
	const float Health = Followed->IsDead() ? 0.f : HealthSet->GetHealth();
	const float FullHealth = HealthSet->GetMaxHealth();
	SetHealthValue(FMath::CeilToInt(Health));
	SetHealthShare(FullHealth > 0.f ? Health / FullHealth : 0.f);
	const UEvacSurvivorDefinition* Definition = Followed->GetSurvivor();
	if (IsValid(Definition))
	{
		SetSurvivorName(Definition->DisplayName);
		SetPortrait(Definition->Portrait);
	}
	SetBeingLifted(Followed->IsDead() && IsValid(Followed->GetReviveSpot()->GetCurrentUser()));
	SetDown(Followed->IsDead());
	SetPresent(IsValid(Definition));
}

void UEvacVitalsViewModel::OnVitalsChanged()
{
	Refresh();
}

void UEvacVitalsViewModel::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	Refresh();
}
