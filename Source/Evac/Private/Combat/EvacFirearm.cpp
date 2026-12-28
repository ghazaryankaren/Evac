#include "Combat/EvacFirearm.h"

#include "Characters/EvacCharacter.h"
#include "Combat/EvacGameplayAbility.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacWeaponDefinition.h"

namespace UE::Evac::Firearm
{
	const UEvacWeaponDefinition* GetFirearmInHand(const FGameplayAbilityActorInfo* ActorInfo)
	{
		const AEvacCharacter* Character = UEvacGameplayAbility::GetEvacCharacter(ActorInfo);
		const UEvacEquipmentComponent* Equipment = IsValid(Character) ? Character->GetEquipment() : nullptr;
		const bool bArmed = IsValid(Equipment) && Equipment->IsArmedWith(EEvacWeaponSlot::Firearm);
		return bArmed ? Equipment->GetActiveWeapon() : nullptr;
	}
}
