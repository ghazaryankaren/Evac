#include "Combat/EvacMeleeComboDefinition.h"

#include "Animation/AnimMontage.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "EvacMeleeComboDefinition"

#if WITH_EDITOR
EDataValidationResult UEvacMeleeComboDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (Hits.IsEmpty())
	{
		Context.AddError(LOCTEXT("NoHits", "Combo has no hits, its tools could not attack."));
		Result = EDataValidationResult::Invalid;
	}
	if (Hits.Num() > MaxHits)
	{
		Context.AddError(FText::Format(LOCTEXT("TooManyHits", "Combo has {0} hits, a client can ask the server for {1} at most."),
			Hits.Num(), MaxHits));
		Result = EDataValidationResult::Invalid;
	}
	for (const FEvacMeleeHit& Hit : Hits)
	{
		if (!IsValid(Hit.Montage))
		{
			Context.AddError(LOCTEXT("NoMontage", "One of the hits has no montage."));
			Result = EDataValidationResult::Invalid;
		}
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
