#include "Animation/EvacAnimNotify_PutDownGasCan.h"

#include "Animation/EvacPour.h"
#include "Components/SkeletalMeshComponent.h"
#include "Vehicle/EvacGasCan.h"

FString UEvacAnimNotify_PutDownGasCan::GetNotifyName_Implementation() const
{
	return TEXT("Put Down Gas Can");
}

void UEvacAnimNotify_PutDownGasCan::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	// The body's pose ticks even when it is not rendered, see AEvacCharacter, so the server gets this notify for everyone who
	// pours.
	const bool bServer = IsValid(MeshComp) && IsValid(MeshComp->GetOwner()) && MeshComp->GetOwner()->HasAuthority();
	if (AEvacGasCan* GasCan = bServer ? UE::Evac::Pour::FindCan(MeshComp) : nullptr)
	{
		GasCan->PutDownWhilePouring();
	}
}
