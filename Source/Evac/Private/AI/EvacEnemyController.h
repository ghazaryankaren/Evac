#pragma once

#include "CoreMinimal.h"
#include "AI/EvacAIController.h"
#include "EvacEnemyController.generated.h"

class AEvacVehicle;
class UEvacEnemyDefinition;
class UEvacVehicleAwarenessComponent;

/**
 * Controls an enemy. It is unaware of the survivors at first, alerts nearby enemies once it notices them, and chases their
 * vehicle.
 */
UCLASS()
class AEvacEnemyController final : public AEvacAIController
{
	GENERATED_BODY()

public:
	AEvacEnemyController();

	const UEvacEnemyDefinition* GetEnemyDefinition() const;

	virtual void StandDown() override;

	bool HasTargetIn(const AEvacVehicle* Vehicle) const;

	/** Raises the alarm about the driver of a vehicle that this enemy is starting to chase. */
	void NoticeDriver(AEvacCharacter* Driver, const FVector& VehicleLocation);

	/**
	 * Keeps the chase going whether or not the vehicle is in sight. Rider becomes the target if there is none, or if the current
	 * one has been out of sight for a while.
	 */
	void FollowVehicle(const AEvacVehicle* Vehicle, AEvacCharacter* Rider);

	/** Ends the chase. From now on the target can be forgotten like anyone else out of sight. */
	void LoseVehicle();

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void StartBrain() override;
	virtual void StopBrain(const FString& Reason) override;
	virtual void BecomeAlerted(AEvacCharacter* InTarget, const FVector& Location, const bool bTellOthers) override;
	virtual bool IsKeptInMind(const AEvacCharacter* Somebody) const override;

private:
	/** Sets or clears the tag that marks an unaware character for the damage calculation. */
	void SetUnawareTag(const bool bUnaware);

	/** Tells nearby enemies about the target. They do not pass it on. */
	void RaiseAlarm() const;

	UPROPERTY(VisibleAnywhere, Category = "Evac|AI")
	TObjectPtr<UEvacVehicleAwarenessComponent> VehicleAwareness;
};
