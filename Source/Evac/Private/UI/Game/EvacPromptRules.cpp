#include "UI/Game/EvacPromptRules.h"

FEvacSeatPrompt FEvacPromptRules::Describe(const FEvacSeatFacts& Facts)
{
	FEvacSeatPrompt Prompt;
	if (!Facts.Refusal.IsEmpty())
	{
		Prompt.Refuse = Facts.Refusal;
	}
	else if (Facts.bExitOffered && !Facts.ExitAction.IsEmpty())
	{
		Prompt.Action = Facts.ExitAction;
		Prompt.Refuse = Facts.NoFuelNote;
	}
	return Prompt;
}
