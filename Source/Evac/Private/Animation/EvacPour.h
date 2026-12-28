#pragma once

#include "CoreMinimal.h"

class AEvacGasCan;
class USkeletalMeshComponent;

/** Shared by the notifies of the pouring animations. */
namespace UE::Evac::Pour
{
	/** Null if the mesh's owner is not carrying a gas can, and in the animation editor, where the owner is a preview actor. */
	AEvacGasCan* FindCan(const USkeletalMeshComponent* MeshComp);
}
