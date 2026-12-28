#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacBounceSound.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/Actor.h"
#include "EvacGrenade.generated.h"

class UEvacGrenadeDefinition;
class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;

/** Spawned by the server, which owns its flight and its blast. Replicates to everyone along with its movement. */
UCLASS()
class AEvacGrenade final : public AActor
{
	GENERATED_BODY()

public:
	AEvacGrenade();

	/** Server only, before the spawn is finished. Velocity is in world space. */
	void Launch(const UEvacGrenadeDefinition* InDefinition, const FVector& Velocity);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PostNetReceiveVelocity(const FVector& NewVelocity) override;

private:
	UFUNCTION()
	void OnRep_Definition();

	/** Called on every machine that simulates the flight. */
	UFUNCTION()
	void OnBounce(const FHitResult& Hit, const FVector& ImpactVelocity);

	void ApplyDefinition();

	/** Server only. Works once. */
	void Explode();

	/** Also hides the grenade itself. Reliable, because a guest who lost the packet would not see the blast at all. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastExploded(FVector Location);

	FEvacBounceSound BounceSound;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Grenade")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Grenade")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Grenade")
	TObjectPtr<UProjectileMovementComponent> Movement;

	UPROPERTY(ReplicatedUsing = OnRep_Definition)
	TObjectPtr<const UEvacGrenadeDefinition> Definition;

	FTimerHandle FuseTimerHandle;
	bool bExploded = false;
};
