#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EvacInteractionDefinition.generated.h"

class AEvacSurvivorCharacter;
class UAnimMontage;
class UAnimNotify;

/** One type of interaction. Designers add a new type as an asset, with no code changes. */
UCLASS(BlueprintType, Const)
class UEvacInteractionDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Null when the interaction completes at once. */
	UAnimMontage* GetFinishMontageFor(const AEvacSurvivorCharacter* Character) const;

	bool IsHold() const
	{
		return HoldDuration > 0.f;
	}

	/** Returns the time of HoldDoneNotify in the hold montage, or HoldDuration if there is none, s. */
	float GetHoldTime() const;

	/**
	 * Returns the time of the first notify of the class in the hold montage, in play time at the montage's rate, s. Below 0 if
	 * there is none.
	 */
	float GetNotifyTime(const TSubclassOf<UAnimNotify> NotifyClass) const;

	bool ShouldHoldEndAtNotify() const;

	bool HasUseSpot() const
	{
		return UseSpotDistance > 0.f;
	}

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** The verb in the prompt, for example "Open". From the string table. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Interaction")
	FText ActionText;

	/** 0: a single press. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (ClampMin = "0", Units = "s"))
	float HoldDuration = 0.f;

	/** Measured to the target's prompt point. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Interaction", meta = (ClampMin = "0", Units = "cm"))
	float Range = 200.f;

	/** Loops through its own sections. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction|Animation")
	TObjectPtr<UAnimMontage> HoldMontage;

	/** The hold completes at the first notify of this class, and the montage plays on. Empty: the hold lasts HoldDuration. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction|Animation", meta = (EditCondition = "HoldMontage != nullptr"))
	TSubclassOf<UAnimNotify> HoldDoneNotify;

	/** Played after the hold or the press completes. Empty: the interaction completes at once. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction|Animation")
	TObjectPtr<UAnimMontage> FinishMontage;

	/** When the foot or the hand reaches the target and the interaction completes. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction|Animation", meta = (ClampMin = "0", Units = "s", EditCondition = "FinishMontage != nullptr"))
	float FinishImpactTime = 0.f;

	/** When the montage blends out and the character is free to move. 0: it plays to the end. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction|Animation", meta = (ClampMin = "0", Units = "s", EditCondition = "FinishMontage != nullptr"))
	float FinishEndTime = 0.f;

	/** Holsters whatever is in hand for the whole interaction. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction|Animation")
	bool bFreesHands = false;

	/** Skips the finish montage with a firearm in hand, because a montage that moves both arms would wave the gun around. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction|Animation", meta = (EditCondition = "FinishMontage != nullptr"))
	bool bInstantWithFirearm = false;

	/** Tuned so that a shoulder or a foot reaches the target. 0: used from wherever the character stands. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction|Use Spot", meta = (ClampMin = "0", Units = "cm"))
	float UseSpotDistance = 0.f;

	/** For a hold without its montage, see UEvacInteractableComponent::SetPlainHold. Such a spot has no side offset. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction|Use Spot", meta = (ClampMin = "0", Units = "cm", EditCondition = "UseSpotDistance > 0"))
	float PlainUseSpotDistance = 50.f;

	/** Positive is to the right of the character facing the target, negative to the left. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction|Use Spot", meta = (Units = "cm", EditCondition = "UseSpotDistance > 0"))
	float UseSpotSideOffset = 0.f;

	/**
	 * The character walks there before the hold or the finish montage begins. Off: they are moved there over MoveToUseSpotTime
	 * while the hold runs.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction|Use Spot", meta = (EditCondition = "UseSpotDistance > 0"))
	bool bWalkToUseSpot = false;

	/** Part of the hold, not added to it. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction|Use Spot", meta = (ClampMin = "0.01", Units = "s", EditCondition = "UseSpotDistance > 0"))
	float MoveToUseSpotTime = 0.25f;
};
