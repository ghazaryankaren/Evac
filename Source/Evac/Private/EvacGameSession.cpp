#include "EvacGameSession.h"

#include "Evac.h"

FString AEvacGameSession::ApproveLogin(const FString& Options)
{
	// Runs before the engine's own check, whose answer is an English sentence, not a code.
	if (AtCapacity(/*bSpectator=*/false))
	{
		UE_LOG(LogEvac, Log, TEXT("Session: a player is turned away, all %d places are taken"), MaxPlayers);
		return GameFullError;
	}
	return Super::ApproveLogin(Options);
}
