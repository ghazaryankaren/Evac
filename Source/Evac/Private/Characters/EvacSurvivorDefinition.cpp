#include "Characters/EvacSurvivorDefinition.h"

#include "Animation/AnimInstance.h"
#include "Engine/SkeletalMesh.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "EvacSurvivorDefinition"

const FEvacHolster* UEvacSurvivorDefinition::FindHolster(const UEvacWeaponDefinition* Weapon) const
{
	if (!IsValid(Weapon))
	{
		return nullptr;
	}
	const FEvacHolster* ByHold = HoldHolsters.Find(Weapon->Hold);
	return ByHold != nullptr ? ByHold : Holsters.Find(Weapon->Slot);
}

TSubclassOf<UAnimInstance> UEvacSurvivorDefinition::FindArmedLayers(const UEvacWeaponDefinition* Weapon) const
{
	if (!IsValid(Weapon))
	{
		return nullptr;
	}
	if (const TSubclassOf<UAnimInstance>* ByHold = HoldLayers.Find(Weapon->Hold); ByHold != nullptr && IsValid(*ByHold))
	{
		return *ByHold;
	}
	const TSubclassOf<UAnimInstance>* BySlot = ArmedLocomotionLayers.Find(Weapon->Slot);
	return BySlot != nullptr ? *BySlot : nullptr;
}

FPrimaryAssetId UEvacSurvivorDefinition::GetPrimaryAssetId() const
{
	static const FPrimaryAssetType SurvivorType(TEXT("Survivor"));
	return FPrimaryAssetId(SurvivorType, GetFName());
}

#if WITH_EDITOR
EDataValidationResult UEvacSurvivorDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (!IsValid(VisibleMesh))
	{
		Context.AddError(LOCTEXT("NoMesh", "Survivor has no visible mesh."));
		Result = EDataValidationResult::Invalid;
	}

	if (!IsValid(LocomotionLayers))
	{
		Context.AddError(LOCTEXT("NoLayers", "Survivor has no locomotion layers, the body would stand in the reference pose."));
		Result = EDataValidationResult::Invalid;
	}

	// Enemy bodies use this class too, and they have no name.
	if (!DisplayName.IsEmpty() && !DisplayName.IsFromStringTable())
	{
		Context.AddWarning(LOCTEXT("NameNotLocalized", "Survivor name is not from a string table, it will not be translated."));
	}

	if (IsValid(VisibleMesh))
	{
		for (const TPair<FName, TObjectPtr<UMaterialInterface>>& Slot : OutfitMaterials)
		{
			const bool bOnMesh = VisibleMesh->GetMaterials().ContainsByPredicate([&Slot](const FSkeletalMaterial& Material)
			{
				return Material.MaterialSlotName == Slot.Key;
			});
			if (!bOnMesh)
			{
				Context.AddError(FText::Format(LOCTEXT("NoSlot", "Outfit slot {0} is not on the visible mesh."),
					FText::FromName(Slot.Key)));
				Result = EDataValidationResult::Invalid;
			}
		}
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
