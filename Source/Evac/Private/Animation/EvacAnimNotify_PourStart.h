#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "EvacAnimNotify_PourStart.generated.h"

class UAnimSequenceBase;
class USkeletalMeshComponent;

/**
 * From here to Evac Pour Stop, the tank's bar rises, so the bar moves exactly while the fuel is visible. Every machine follows
 * the animation it plays itself.
 */
UCLASS(meta = (DisplayName = "Evac Pour Start"))
class UEvacAnimNotify_PourStart final : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual FString GetNotifyName_Implementation() const override
	{
		return TEXT("Pour Start");
	}
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;
};
