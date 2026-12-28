#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "EvacObjectiveSet.generated.h"

/** One thing to do on the way out: the line the HUD shows, the event that finishes it, the actor its marker points at. */
USTRUCT(BlueprintType)
struct FEvacObjectiveStep
{
	GENERATED_BODY()

	/** The line at the top of the screen, from the string table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FText Text;

	/** The event that finishes the step. If it has happened before the step comes up, the step is skipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (Categories = "Objective"))
	FGameplayTag CompletedBy;

	/**
	 * Any of these also finishes the step: later events that make it unnecessary. Without them the list would stay on a step the
	 * players have already gone past.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (Categories = "Objective"))
	FGameplayTagContainer AlsoCompletedBy;

	/** The marker points at the nearest actor with this tag. Empty: no marker. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FName MarkerActorTag;

	/** The name on the marker; the HUD adds the distance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FText MarkerText;

	/** Icon on the marker and next to the objective text, as a key in UEvacMarkerWidget::IconTextures ("door"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FName MarkerIcon;

	/** Short note shown when the step is done. Empty: none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FText DoneText;
};

/**
 * The objectives of a map, in order. A designer writes the steps and picks the event that finishes each one; the code and the
 * level report the events, the game state walks the list on the server, and every HUD shows the current step.
 */
UCLASS(BlueprintType, Const)
class UEvacObjectiveSet final : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/**
	 * Returns the current step after these events have happened: from Current on, skips every step whose event is among them and
	 * stops at the first whose event is not.
	 */
	static int32 Advance(const TArray<FGameplayTag>& StepEvents, const TSet<FGameplayTag>& Happened, const int32 Current);

	/** Returns the step to go back to once Event no longer counts: the one before Current that it completed, otherwise Current. */
	static int32 GoBack(const TArray<FGameplayTag>& StepEvents, const FGameplayTag& Event, const int32 Current);

	/** Returns the event that finishes a step: its own, or the one from AlsoCompletedBy that happened instead. */
	static FGameplayTag GetStepEvent(const FEvacObjectiveStep& Step, const TSet<FGameplayTag>& Happened);

	/**
	 * Returns the step one player sees while the list is at Current. The step of taking weapons waits for every player, so a
	 * player who already has theirs (bArmed) sees the next step.
	 */
	static int32 GetStepFor(const TArray<FEvacObjectiveStep>& InSteps, const int32 Current, const bool bArmed);

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Objectives")
	TArray<FEvacObjectiveStep> Steps;
};
