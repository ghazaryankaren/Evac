#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "EvacAnimNotify_PutDownGasCan.generated.h"

class UAnimSequenceBase;
class USkeletalMeshComponent;

/**
 * Puts the gas can on the floor below the hand, while the pour continues to the end of the hold. Only the server acts on this
 * notify, because the can replicates.
 */
UCLASS(meta = (DisplayName = "Evac Put Down Gas Can"))
class UEvacAnimNotify_PutDownGasCan final : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual FString GetNotifyName_Implementation() const override;
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;
};
