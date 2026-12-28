#pragma once

#include "CoreMinimal.h"
#include "Engine/LocalPlayer.h"
#include "EvacLocalPlayer.generated.h"

/**
 * Uses the name typed in the main menu as the player's nickname. The engine sends the nickname with every login, host and guest
 * alike, and the game mode copies it to the player state, so nothing else has to pass the name along.
 */
UCLASS(MinimalAPI)
class UEvacLocalPlayer final : public ULocalPlayer
{
	GENERATED_BODY()

public:
	virtual FString GetNickname() const override;

	/** Overrides the name from the main menu and is not saved. For running a second player on the same computer. */
	void SetNameForThisRun(const FString& Name)
	{
		NameForThisRun = Name;
	}

private:
	FString NameForThisRun;
};
