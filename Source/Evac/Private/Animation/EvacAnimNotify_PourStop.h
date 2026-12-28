#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "EvacAnimNotify_PourStop.generated.h"

class UAnimSequenceBase;
class USkeletalMeshComponent;

/**
 * The tank is full at this point. The fuel cap's interaction uses this class as its Hold Done Notify, so from here on the player
 * can release the button.
 */
UCLASS(meta = (DisplayName = "Evac Pour Stop"))
class UEvacAnimNotify_PourStop final : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual FString GetNotifyName_Implementation() const override
	{
		return TEXT("Pour Stop");
	}
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;
};
