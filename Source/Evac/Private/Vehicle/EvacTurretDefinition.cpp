#include "Vehicle/EvacTurretDefinition.h"

#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "EvacTurretDefinition"

#if WITH_EDITOR
EDataValidationResult UEvacTurretDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (!IsValid(Mesh))
	{
		Context.AddError(LOCTEXT("NoMesh", "Turret has no mesh."));
		Result = EDataValidationResult::Invalid;
	}
	else if (!IsValid(Mesh->FindSocket(MuzzleSocket)) && Mesh->GetRefSkeleton().FindBoneIndex(MuzzleSocket) == INDEX_NONE)
	{
		Context.AddError(FText::Format(LOCTEXT("NoMuzzle", "The mesh has no socket {0}, the flash would be at the pivot."),
			FText::FromName(MuzzleSocket)));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
