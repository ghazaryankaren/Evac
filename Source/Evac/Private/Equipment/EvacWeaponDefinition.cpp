#include "Equipment/EvacWeaponDefinition.h"

#include "Animation/AnimMontage.h"
#include "Combat/EvacMeleeComboDefinition.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Interaction/EvacInteractionDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "EvacWeaponDefinition"

bool UEvacWeaponDefinition::HasSkeletalMesh() const
{
	return IsValid(Cast<USkeletalMesh>(Mesh));
}

FPrimaryAssetId UEvacWeaponDefinition::GetPrimaryAssetId() const
{
	static const FPrimaryAssetType WeaponType(TEXT("Weapon"));
	return FPrimaryAssetId(WeaponType, GetFName());
}

#if WITH_EDITOR
EDataValidationResult UEvacWeaponDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (!IsValid(Mesh))
	{
		Context.AddError(LOCTEXT("NoMesh", "Weapon has no mesh."));
		Result = EDataValidationResult::Invalid;
	}
	if (!IsValid(PickupInteraction))
	{
		Context.AddError(LOCTEXT("NoPickup", "Weapon has no pickup interaction, it could not be taken from the floor."));
		Result = EDataValidationResult::Invalid;
	}
	if (IsFirearm() && !IsValid(FireMontage))
	{
		Context.AddError(LOCTEXT("NoFireMontage", "Firearm has no fire montage, it could not fire."));
		Result = EDataValidationResult::Invalid;
	}
	if (IsFirearm() && !IsValid(LootAmmoInteraction))
	{
		Context.AddError(LOCTEXT("NoLootAmmo", "Firearm has no ammo interaction, its rounds could not be taken from the floor."));
		Result = EDataValidationResult::Invalid;
	}
	if (IsFirearm() && !IsValid(ReloadMontage))
	{
		Context.AddWarning(LOCTEXT("NoReloadMontage", "Firearm has no reload montage, it reloads without an animation or sounds."));
	}
	if (!IsFirearm() && !IsValid(MeleeCombo))
	{
		Context.AddError(LOCTEXT("NoCombo", "Tool has no combo, it could not hit."));
		Result = EDataValidationResult::Invalid;
	}
	if (IsFirearm() && AmmoType == EEvacAmmoType::None)
	{
		Context.AddWarning(LOCTEXT("NoAmmoType", "Firearm has no ammo type, its spare rounds are not shared with any other weapon."));
	}
	if (!IsValid(HUDIcon))
	{
		Context.AddWarning(LOCTEXT("NoIcon", "Weapon has no HUD icon, its button and its inventory card stay without a picture."));
	}
	if (DisplayName.IsEmpty())
	{
		Context.AddWarning(LOCTEXT("NoName", "Weapon has no display name."));
	}
	else if (!DisplayName.IsFromStringTable())
	{
		Context.AddWarning(LOCTEXT("NameNotLocalized", "Weapon name is not from a string table, it will not be translated."));
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
