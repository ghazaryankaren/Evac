#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "EvacVehicleAwarenessComponent.generated.h"

class AActor;
class AEvacEnemyCharacter;
class AEvacEnemyController;
class AEvacVehicle;
class UEvacEnemyDefinition;

/**
 * Notices a vehicle that a survivor drives near the enemy, and keeps the enemy aware of it for as long as the chase lasts. Looks
 * around only while some vehicle's engine is on. Exists on the server only, like its controller.
 */
UCLASS()
class UEvacVehicleAwarenessComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvacVehicleAwarenessComponent();

	/** Called when the enemy's tree starts. The enemy does not know of any vehicle yet. */
	void StartLooking();

	void StopLooking();

	void ForgetVehicle()
	{
		ChasedVehicle = nullptr;
	}

	/** True even while the vehicle is out of sight. False for null. */
	bool IsChasing(const AActor* Vehicle) const;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Never null: only an enemy's controller has this component. */
	AEvacEnemyController* GetController() const;

	void OnEngineStarted();

	/** Looks around once and schedules the next look, unless every engine is off and nothing is being chased. */
	void LookAround();

	/** Keeps the enemy after the chased vehicle's occupants, or gives up once the vehicle is empty or too far away. */
	void ContinueChase(const AEvacEnemyCharacter* Enemy, const UEvacEnemyDefinition* Type);

	/**
	 * Returns false if there is no path to a vehicle the enemy would chase. Such a path search is expensive, so the next look
	 * should come later.
	 */
	bool LookForVehicle(const AEvacEnemyCharacter* Enemy, const UEvacEnemyDefinition* Type);

	/** Whether no building or floor stands between the enemy and the vehicle. Street clutter does not count. */
	bool IsInOpenWith(const AEvacEnemyCharacter* Enemy, const AEvacVehicle* Vehicle) const;

	/** Whether the enemy can walk to a spot from which it could attack the vehicle, without a long detour. */
	bool HasWayToAttack(const AEvacEnemyCharacter* Enemy, const UEvacEnemyDefinition* Type, const AEvacVehicle* Vehicle) const;

	TWeakObjectPtr<AEvacVehicle> ChasedVehicle;

	/** Active while any engine is on or a vehicle is being chased. */
	FTimerHandle LookTimerHandle;
};
