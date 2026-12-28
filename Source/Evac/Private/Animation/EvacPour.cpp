#include "Animation/EvacPour.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Vehicle/EvacGasCan.h"

namespace UE::Evac::Pour
{
	AEvacGasCan* FindCan(const USkeletalMeshComponent* MeshComp)
	{
		const AEvacSurvivorCharacter* Pourer = IsValid(MeshComp) ? Cast<AEvacSurvivorCharacter>(MeshComp->GetOwner()) : nullptr;
		return IsValid(Pourer) ? Pourer->GetCarriedGasCan() : nullptr;
	}
}
