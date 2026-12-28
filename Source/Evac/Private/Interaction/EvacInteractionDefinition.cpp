#include "Interaction/EvacInteractionDefinition.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimSequenceBase.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Equipment/EvacEquipmentComponent.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "EvacInteractionDefinition"

UAnimMontage* UEvacInteractionDefinition::GetFinishMontageFor(const AEvacSurvivorCharacter* Character) const
{
	const UEvacEquipmentComponent* Equipment = IsValid(Character) ? Character->GetEquipment() : nullptr;
	if (bInstantWithFirearm && IsValid(Equipment) && Equipment->IsArmedWith(EEvacWeaponSlot::Firearm))
	{
		return nullptr;
	}
	return FinishMontage;
}

namespace EvacInteractionDefinition
{
	/**
	 * Returns play time at the montage's own rate, s. Also finds a notify on an animation in its segments. Below 0 if there is
	 * none.
	 */
	float FindNotifyTime(const UAnimMontage* Montage, const TSubclassOf<UAnimNotify>& NotifyClass)
	{
		if (!IsValid(Montage) || !IsValid(NotifyClass))
		{
			return -1.f;
		}
		float First = -1.f;
		// Keeps the earliest time seen so far.
		const auto ConsiderTime = [&First](float TrackTime)
		{
			if (TrackTime >= 0.f && (First < 0.f || TrackTime < First))
			{
				First = TrackTime;
			}
		};
		for (const FAnimNotifyEvent& Event : Montage->Notifies)
		{
			if (IsValid(Event.Notify) && Event.Notify->IsA(NotifyClass))
			{
				ConsiderTime(Event.GetTriggerTime());
			}
		}
		for (const FSlotAnimationTrack& Slot : Montage->SlotAnimTracks)
		{
			for (const FAnimSegment& Segment : Slot.AnimTrack.AnimSegments)
			{
				const UAnimSequenceBase* Animation = Segment.GetAnimReference();
				if (!IsValid(Animation))
				{
					continue;
				}
				for (const FAnimNotifyEvent& Event : Animation->Notifies)
				{
					const float Time = Event.GetTriggerTime();
					const bool bPlays = Time >= Segment.AnimStartTime && Time <= Segment.AnimEndTime;
					if (bPlays && IsValid(Event.Notify) && Event.Notify->IsA(NotifyClass))
					{
						// Convert the animation's time to the montage's track, and then to play time at the montage's rate.
						ConsiderTime(Segment.StartPos + (Time - Segment.AnimStartTime) / Segment.GetValidPlayRate());
					}
				}
			}
		}
		return First < 0.f ? -1.f : First / FMath::Max(Montage->RateScale, KINDA_SMALL_NUMBER);
	}
}

FPrimaryAssetId UEvacInteractionDefinition::GetPrimaryAssetId() const
{
	static const FPrimaryAssetType InteractionType(TEXT("Interaction"));
	return FPrimaryAssetId(InteractionType, GetFName());
}

float UEvacInteractionDefinition::GetNotifyTime(const TSubclassOf<UAnimNotify> NotifyClass) const
{
	return EvacInteractionDefinition::FindNotifyTime(HoldMontage, NotifyClass);
}

float UEvacInteractionDefinition::GetHoldTime() const
{
	const float NotifyTime = GetNotifyTime(HoldDoneNotify);
	return NotifyTime > 0.f ? NotifyTime : HoldDuration;
}

bool UEvacInteractionDefinition::ShouldHoldEndAtNotify() const
{
	return GetNotifyTime(HoldDoneNotify) > 0.f;
}

#if WITH_EDITOR
EDataValidationResult UEvacInteractionDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (ActionText.IsEmpty())
	{
		Context.AddError(LOCTEXT("NoAction", "Interaction has no action text, the prompt would be empty."));
		Result = EDataValidationResult::Invalid;
	}
	else if (!ActionText.IsFromStringTable())
	{
		Context.AddWarning(LOCTEXT("ActionNotLocalized", "Action text is not from a string table, it will not be translated."));
	}

	if (Range <= 0.f)
	{
		Context.AddError(LOCTEXT("NoRange", "Interaction range must be above zero."));
		Result = EDataValidationResult::Invalid;
	}

	if (IsValid(FinishMontage) && FinishImpactTime > FinishMontage->GetPlayLength())
	{
		Context.AddError(LOCTEXT("ImpactAfterEnd", "Finish impact time is after the end of the finish montage."));
		Result = EDataValidationResult::Invalid;
	}

	if (IsValid(FinishMontage) && FinishEndTime > 0.f && FinishEndTime < FinishImpactTime)
	{
		Context.AddError(LOCTEXT("EndBeforeImpact", "Finish end time is before the impact time; the thing would never react."));
		Result = EDataValidationResult::Invalid;
	}

	if (UseSpotDistance > Range)
	{
		Context.AddWarning(LOCTEXT("SpotOutOfRange",
			"The use spot is farther than the range, the character would walk away from the thing."));
	}

	if (IsValid(HoldDoneNotify) && !ShouldHoldEndAtNotify())
	{
		Context.AddWarning(LOCTEXT("HoldDoneNotifyMissing",
			"Hold Done Notify is set, but the hold montage has no such notify: the hold lasts Hold Duration."));
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
