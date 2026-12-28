#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "EvacGameMode.generated.h"

class AController;
class AEvacSurvivorCharacter;
class APawn;
class APlayerController;
class UEvacBotDefinition;
class UEvacBotSurvivorComponent;
class UEvacReturnComponent;
class UEvacSurvivorDefinition;

/**
 * The game mode for a co-op session on a listen server.
 *
 * A player gets the survivor they picked in the lobby. Without a pick, or when someone already plays that one, survivors are
 * assigned in the order of joining. The pawn and controller classes are set in the Blueprint child.
 */
UCLASS(Abstract)
class AEvacGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AEvacGameMode();

	virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform) override;

	/** A player who joins while the bot plays gets the bot's survivor instead of a new one. */
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;

	UEvacReturnComponent* GetReturnComponent() const
	{
		return ReturnComponent;
	}
	UEvacBotSurvivorComponent* GetBotSurvivorComponent() const
	{
		return BotSurvivorComponent;
	}

	/** Null: no bot. */
	const UEvacBotDefinition* GetBotDefinition() const
	{
		return BotDefinition;
	}

	/** Returns the first survivor in SurvivorOrder that no other character plays, null when all are taken. */
	const UEvacSurvivorDefinition* ChooseFreeSurvivor(const AEvacSurvivorCharacter* ForCharacter) const;

	/**
	 * Called when a survivor picks up a weapon. Once every player has one, the objectives are told. The bot brings its own and
	 * does not count.
	 */
	void OnWeaponTaken();

	/**
	 * Ends the match once everyone is aboard: the results show, players cannot move, and AI stops thinking. Only the first call
	 * has an effect.
	 */
	void EndMatch();

protected:
	virtual void BeginPlay() override;

private:
	/** Whether no character except this one plays that survivor. */
	bool IsSurvivorFree(const UEvacSurvivorDefinition* Survivor, const AEvacSurvivorCharacter* ForCharacter) const;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacReturnComponent> ReturnComponent;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacBotSurvivorComponent> BotSurvivorComponent;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Survivors")
	TArray<TObjectPtr<const UEvacSurvivorDefinition>> SurvivorOrder;

	/** The data of the bot, the second survivor when there is no second player. Empty: no bot. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Bot")
	TObjectPtr<const UEvacBotDefinition> BotDefinition;
};
