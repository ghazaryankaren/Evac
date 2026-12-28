#include "UI/Game/EvacObjectiveCounter.h"

#include "EvacGameState.h"
#include "Objectives/EvacObjectiveSet.h"

int32 FEvacObjectiveCounter::GetTotal(const int32 NumSteps)
{
	constexpr int32 LastSteps = 2;
	return NumSteps + LastSteps;
}

int32 FEvacObjectiveCounter::GetNumber(const int32 NumSteps, const int32 Index, const EEvacMatchPhase Phase)
{
	if (Phase >= EEvacMatchPhase::Boarding)
	{
		return GetTotal(NumSteps);
	}
	return Phase == EEvacMatchPhase::Hold ? NumSteps + 1 : FMath::Min(Index, NumSteps) + 1;
}

const FText& FEvacObjectiveCounter::UpdateNote(const TArray<FEvacObjectiveStep>& Steps, const int32 Index, const double Now)
{
	if (SeenIndex != INDEX_NONE && Index > SeenIndex)
	{
		for (int32 Done = FMath::Min(Index, Steps.Num()) - 1; Done >= SeenIndex; --Done)
		{
			if (!Steps[Done].DoneText.IsEmpty())
			{
				Note = Steps[Done].DoneText;
				NoteUntil = Now + NoteTime;
				break;
			}
		}
	}
	SeenIndex = Index;
	if (Now >= NoteUntil)
	{
		Note = FText::GetEmpty();
	}
	return Note;
}

double FEvacObjectiveCounter::GetNoteSecondsLeft(const double Now) const
{
	return Note.IsEmpty() ? 0.0 : FMath::Max(0.0, NoteUntil - Now);
}
