#pragma once

#include "CoreMinimal.h"
#include "AITypes.h"
#include "GenericTeamAgentInterface.h"
#include "Subsystems/WorldSubsystem.h"
#include "EvacBotWatchSubsystem.generated.h"

class AAIController;
class ACharacter;
class UCharacterMovementComponent;
class UPathFollowingComponent;
struct FPathFollowingResult;
struct FVisualLogEntry;

/**
 * Watches the bot on the server and logs what holds it up, for automated playthroughs that would otherwise show no reason:
 *   EVAC_STUCK_WATCH once a second while the bot wants to move but has moved by less than 5 cm for 2 s. It wants to move while
 *     its path is "Moving", and also while it keeps requesting moves that end at once, which leaves the path idle by the end of
 *     every frame;
 *   EVAC_RIDE_WATCH once a second when only one of the bot and its player has been in a vehicle for 3 s or more.
 * Test scripts take the absence of these lines as "not stuck", so the watch is on wherever a test can run: in the editor, where a
 * scripted play session looks like any other, and in a game started with the keys of UEvacStandSubsystem. Evac.Debug.BotWatch 0
 * turns it off. What the bot is doing comes from its controller's Visual Logger snapshot, the rest from engine types.
 */
UCLASS()
class UEvacBotWatchSubsystem final : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UEvacBotWatchSubsystem* Get(const UObject* WorldContext);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Deinitialize() override;
	virtual void Tick(const float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	/** World times, s. Below 0 for none. */
	struct FWatch
	{
		FVector Anchor = FVector::ZeroVector;
		double AnchorTime = -1.0;
		double LastStuckLog = -1.0;

		/** Since when only one of the bot and its player has been in a vehicle. */
		double ApartSince = -1.0;
		double LastRideLog = -1.0;

		/** Moves that path following has finished since the last check, and the binding that counts them. */
		int32 FinishedMoves = 0;
		TWeakObjectPtr<UPathFollowingComponent> Path;
		FDelegateHandle FinishedHandle;
	};

	/** Returns the team of the players' survivors, remembered from the last time one was seen on foot. */
	FGenericTeamId FindPlayersTeam();

	void WatchBot(AAIController* Controller, FWatch& Watch, const double Now);
	void OnMoveFinished(FAIRequestID RequestId, const FPathFollowingResult& Result, TWeakObjectPtr<AAIController> Controller);
	void WatchStuck(const AAIController* Controller, const FVisualLogEntry& Snapshot, FWatch& Watch, const double Now) const;
	void WatchRide(const AAIController* Controller, const FVisualLogEntry& Snapshot, FWatch& Watch, const double Now) const;

	/**
	 * Probes the capsule's surroundings and movement. Called only when the bot is already stuck, because it costs physics
	 * queries.
	 */
	static FString DescribeHold(const ACharacter* Bot, const UPathFollowingComponent* Path, const UCharacterMovementComponent* Movement);

	TMap<TWeakObjectPtr<AAIController>, FWatch> Watches;
	FGenericTeamId PlayersTeam = FGenericTeamId::NoTeam;

	/** World time of the next check, s. */
	double NextLook = 0.0;
};
