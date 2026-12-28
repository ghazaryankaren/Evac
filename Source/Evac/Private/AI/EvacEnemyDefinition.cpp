#include "AI/EvacEnemyDefinition.h"

#include "Characters/EvacSurvivorDefinition.h"
#include "Equipment/EvacWeaponDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "EvacEnemyDefinition"

#if WITH_EDITOR
EDataValidationResult UEvacEnemyDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (!IsValid(Body))
	{
		Context.AddError(LOCTEXT("NoBody", "Enemy has no body, it would look like a survivor."));
		Result = EDataValidationResult::Invalid;
	}
	if (BodyVariants.Contains(nullptr))
	{
		Context.AddError(LOCTEXT("EmptyVariant", "One of the body variants is not set."));
		Result = EDataValidationResult::Invalid;
	}
	if (!IsValid(Weapon))
	{
		Context.AddError(LOCTEXT("NoWeapon", "Enemy has no weapon, it could not fight."));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
