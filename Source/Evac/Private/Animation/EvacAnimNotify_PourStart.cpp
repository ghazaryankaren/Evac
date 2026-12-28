#include "Animation/EvacAnimNotify_PourStart.h"

#include "Animation/EvacPour.h"
#include "Components/SkeletalMeshComponent.h"
#include "Vehicle/EvacGasCan.h"

void UEvacAnimNotify_PourStart::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	if (AEvacGasCan* GasCan = UE::Evac::Pour::FindCan(MeshComp))
	{
		GasCan->NoteFlowStarted();
	}
}
