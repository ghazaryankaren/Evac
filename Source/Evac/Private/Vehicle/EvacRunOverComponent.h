#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "EvacRunOverComponent.generated.h"

class AActor;
class AEvacCharacter;
class AEvacVehicle;

/** Hits the enemies that its vehicle runs into and pushes everyone else out of the way. Works only on the server. */
UCLASS(ClassGroup = (Evac))
class UEvacRunOverComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvacRunOverComponent();

	virtual void TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	/** Never null: only a vehicle has this component. */
	AEvacVehicle* GetVehicle() const;

	/**
	 * Returns the living characters outside the vehicle who have no wall between them and it.
	 *
	 * @param Body Bounds of the body in its own space.
	 * @param Ahead Stretches the bounds, world space.
	 */
	TArray<AEvacCharacter*> FindPeopleAhead(const FBoxSphereBounds& Body, const FVector& Ahead) const;

	/**
	 * Hits the enemies in reach before the bodies touch, so that the vehicle does not bounce off their capsules. Returns who was
	 * hit.
	 */
	TArray<AEvacCharacter*> HitEnemies(const FBoxSphereBounds& Body, const FVector& Velocity, const float DeltaSeconds);

	/** One touch is one hit, however many frames it lasts. The damage is credited to the driver, if there is one. */
	void HitEnemy(AEvacCharacter* Enemy, const FVector& Velocity);

	/** Body is the bounds of the vehicle's body in its own space, Velocity is the vehicle's. */
	void PushAside(AEvacCharacter* Character, const FBoxSphereBounds& Body, const FVector& Velocity) const;

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastRunOver(FVector_NetQuantize At, uint8 Kmh);

	/** World time when each enemy hit recently was last in reach, s. */
	TMap<TWeakObjectPtr<AActor>, double> LastHit;

	/** World time of the last push of each character pushed recently, s. */
	TMap<TWeakObjectPtr<AActor>, double> LastPushed;
};
