#include "Waves/EvacSignalSmokeDefinition.h"

#include "Combat/EvacGrenadeDefinition.h"
#include "Engine/StaticMesh.h"
#include "NiagaraSystem.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "EvacSignalSmokeDefinition"

#if WITH_EDITOR
EDataValidationResult UEvacSignalSmokeDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (!IsValid(Mesh))
	{
		Context.AddError(LOCTEXT("NoMesh", "Signal smoke has no mesh."));
		Result = EDataValidationResult::Invalid;
	}
	if (!IsValid(Throw))
	{
		Context.AddError(LOCTEXT("NoThrow", "Signal smoke has no throw, it could not be thrown onto the pad."));
		Result = EDataValidationResult::Invalid;
	}
	if (!IsValid(Smoke))
	{
		Context.AddError(LOCTEXT("NoSmoke", "Signal smoke has no smoke effect."));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
