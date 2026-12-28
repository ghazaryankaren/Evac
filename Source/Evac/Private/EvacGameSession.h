#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameSession.h"
#include "EvacGameSession.generated.h"

/**
 * Turns players away when all places are taken, both in the lobby and in the match. The number of places is the engine's own
 * setting, MaxPlayers of [/Script/Engine.GameSession] in DefaultGame.ini.
 */
UCLASS()
class AEvacGameSession final : public AGameSession
{
	GENERATED_BODY()

public:
	virtual FString ApproveLogin(const FString& Options) override;

	/** The host's answer when all places are taken. A code, so that the player's own menu supplies the wording. */
	static constexpr const TCHAR* GameFullError = TEXT("EvacGameFull");
};
