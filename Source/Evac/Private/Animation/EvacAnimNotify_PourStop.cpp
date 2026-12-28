#include "Animation/EvacAnimNotify_PourStop.h"

#include "Animation/EvacPour.h"
#include "Components/SkeletalMeshComponent.h"
#include "Vehicle/EvacGasCan.h"

void UEvacAnimNotify_PourStop::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	if (AEvacGasCan* GasCan = UE::Evac::Pour::FindCan(MeshComp))
	{
		GasCan->NoteFlowStopped();
	}
}
