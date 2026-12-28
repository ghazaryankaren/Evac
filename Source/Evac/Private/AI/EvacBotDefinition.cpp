#include "AI/EvacBotDefinition.h"

#include "Equipment/EvacWeaponDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "EvacBotDefinition"

#if WITH_EDITOR
EDataValidationResult UEvacBotDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (!IsValid(Weapon))
	{
		Context.AddError(LOCTEXT("NoWeapon", "Bot has no weapon, it could not fight."));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
