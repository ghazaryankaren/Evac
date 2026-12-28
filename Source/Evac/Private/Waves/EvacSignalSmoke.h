#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacBounceSound.h"
#include "GameFramework/Actor.h"
#include "EvacSignalSmoke.generated.h"

class UAudioComponent;
class UEvacSignalSmokeDefinition;
class UNiagaraComponent;
class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;

/** State of the smoke at a given moment of the hold. Every value is 0 to 1. */
struct FEvacSignalSmokePhase
{
	/** Returns the phase at a given time: full smoke until the helicopter starts to descend, none from the touchdown on. */
	static FEvacSignalSmokePhase GetPhaseAt(const float SecondsToTouchdown, const float DescentSeconds);

	/** Returns the velocity that carries an object from From to To in the given time. GravityZ is negative. */
	static FVector GetThrowVelocity(const FVector& From, const FVector& To, const float Seconds, const float GravityZ);

	/** How much new smoke the can emits. */
	float Spawn = 1.f;

	/** How hard the rotor blows the smoke apart. */
	float Wash = 0.f;

	/** How dense the smoke already in the air is. */
	float Opacity = 1.f;
};

/**
 * The smoke can that marks the landing spot for the helicopter. The server throws it, and it replicates like a grenade. Each
 * machine runs the smoke on its own by the hold timer, just like the helicopter: thick until the helicopter descends, blown apart
 * by the rotor, gone once the helicopter stands on the pad.
 */
UCLASS()
class AEvacSignalSmoke final : public AActor
{
	GENERATED_BODY()

public:
	AEvacSignalSmoke();

	/**
	 * Server only, before the spawn is finished: sets the can's data and its velocity, cm/s. With zero velocity the can just
	 * drops.
	 */
	void Launch(const UEvacSignalSmokeDefinition* InDefinition, const FVector& Velocity);

	virtual void BeginPlay() override;
	virtual void Tick(const float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PostNetReceiveVelocity(const FVector& NewVelocity) override;

private:
	UFUNCTION()
	void OnRep_Definition();

	UFUNCTION()
	void OnBounce(const FHitResult& Hit, const FVector& ImpactVelocity);

	void ApplyDefinition();

	/** Starts the hiss and the smoke once the fuse has burned down. */
	void Light();

	UPROPERTY(VisibleAnywhere, Category = "Evac|Signal smoke")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Signal smoke")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Signal smoke")
	TObjectPtr<UProjectileMovementComponent> Movement;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Signal smoke")
	TObjectPtr<UNiagaraComponent> Smoke;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Signal smoke")
	TObjectPtr<UAudioComponent> Hiss;

	UPROPERTY(ReplicatedUsing = OnRep_Definition)
	TObjectPtr<const UEvacSignalSmokeDefinition> Definition;

	/** Time since the can appeared on this machine, s. */
	float Age = 0.f;

	FEvacBounceSound BounceSound;
	bool bLit = false;

	/** The helicopter is on the pad and the smoke has ended for good. */
	bool bOver = false;
};
