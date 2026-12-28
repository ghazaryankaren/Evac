#include "Objectives/EvacObjectiveSet.h"

#include "EvacGameplayTags.h"
#include "Objectives/EvacMarkerIcons.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "EvacObjectiveSet"

int32 UEvacObjectiveSet::Advance(const TArray<FGameplayTag>& StepEvents, const TSet<FGameplayTag>& Happened, const int32 Current)
{
	int32 Step = FMath::Max(Current, 0);
	while (StepEvents.IsValidIndex(Step) && StepEvents[Step].IsValid() && Happened.Contains(StepEvents[Step]))
	{
		++Step;
	}
	return Step;
}

int32 UEvacObjectiveSet::GoBack(const TArray<FGameplayTag>& StepEvents, const FGameplayTag& Event, const int32 Current)
{
	const int32 Step = StepEvents.IndexOfByKey(Event);
	const bool bPassed = Step != INDEX_NONE && Step < Current;
	return bPassed ? Step : Current;
}

FGameplayTag UEvacObjectiveSet::GetStepEvent(const FEvacObjectiveStep& Step, const TSet<FGameplayTag>& Happened)
{
	if (!Happened.Contains(Step.CompletedBy))
	{
		for (const FGameplayTag& Instead : Step.AlsoCompletedBy)
		{
			if (Happened.Contains(Instead))
			{
				return Instead;
			}
		}
	}
	return Step.CompletedBy;
}

int32 UEvacObjectiveSet::GetStepFor(const TArray<FEvacObjectiveStep>& InSteps, const int32 Current, const bool bArmed)
{
	const bool bOwnPartDone = bArmed
		&& InSteps.IsValidIndex(Current)
		&& InSteps[Current].CompletedBy == UE::Evac::GameplayTags::Objective_PlayersArmed;
	return bOwnPartDone ? Current + 1 : Current;
}

#if WITH_EDITOR
EDataValidationResult UEvacObjectiveSet::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	for (int32 Index = 0; Index < Steps.Num(); ++Index)
	{
		const FEvacObjectiveStep& Step = Steps[Index];
		if (Step.Text.IsEmpty())
		{
			Context.AddError(FText::Format(LOCTEXT("NoText", "Step {0} has no text."), Index + 1));
			Result = EDataValidationResult::Invalid;
		}
		if (Step.MarkerIcon.IsNone())
		{
			Context.AddError(FText::Format(
				LOCTEXT("NoPicture", "Step {0} has no picture: the one of the step before would stay on the screen."), Index + 1));
			Result = EDataValidationResult::Invalid;
		}
		else if (!FEvacMarkerIcons::IsKnown(Step.MarkerIcon))
		{
			Context.AddError(FText::Format(
				LOCTEXT("UnknownPicture", "Step {0}: no widget knows the picture {1}, the one of the step before would stay."), Index + 1,
				FText::FromName(Step.MarkerIcon)));
			Result = EDataValidationResult::Invalid;
		}
		if (!Step.CompletedBy.IsValid())
		{
			Context.AddError(FText::Format(
				LOCTEXT("NoEvent", "Step {0} has no event that finishes it: the list would stop there."), Index + 1));
			Result = EDataValidationResult::Invalid;
		}
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
