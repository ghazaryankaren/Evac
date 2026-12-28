#include "Characters/EvacInputDefinition.h"

#include "Equipment/EvacInventory.h"
#include "InputAction.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#include "UObject/UnrealType.h"
#endif

#define LOCTEXT_NAMESPACE "EvacInputDefinition"

#if WITH_EDITOR
EDataValidationResult UEvacInputDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	for (TFieldIterator<FObjectPropertyBase> Property(GetClass(), EFieldIterationFlags::None); Property; ++Property)
	{
		if (!IsValid(Property->GetObjectPropertyValue_InContainer(this)))
		{
			Context.AddError(FText::Format(LOCTEXT("NoAction", "{0} is not set, its button would do nothing."),
				Property->GetDisplayNameText()));
			Result = EDataValidationResult::Invalid;
		}
	}

	for (int32 Place = 0; Place < FEvacInventory::NumPlaces; ++Place)
	{
		if (!IsValid(GetPlaceAction(Place)))
		{
			Context.AddError(FText::Format(LOCTEXT("NoPlaceAction", "Weapon place {0} has no action."), Place));
			Result = EDataValidationResult::Invalid;
		}
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
