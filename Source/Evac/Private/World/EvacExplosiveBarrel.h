#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacStrikeTarget.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/Actor.h"
#include "EvacExplosiveBarrel.generated.h"

class AEvacBreakableBlock;
class UEvacGrenadeDefinition;
class UPrimitiveComponent;
class USphereComponent;
class UStaticMeshComponent;

/**
 * A barrel that blows up when it is shot, rammed or caught in another blast, like a grenade but stronger. The server counts the
 * damage and hurts whoever is in range; every machine shows the blast on its own. The blast's numbers come from grenade data. A
 * barrel next to a roadblock lists the roadblock's blocks. It breaks all of them, no matter how far away, and a marker above it
 * asks players to shoot it.
 */
UCLASS()
class AEvacExplosiveBarrel : public AActor, public IEvacStrikeTarget
{
	GENERATED_BODY()

public:
	AEvacExplosiveBarrel();

	/**
	 * Server only. Applies a hit from a bullet, a tool or a vehicle. By is whoever caused it and gets the credit for the blast;
	 * may be null.
	 */
	void TakeStrike(const float Damage, AActor* By);

	virtual void TakeBullet(const FHitResult& Hit, const FVector& Direction, const FEvacStrike::FBullet& Bullet) override;

	/** The barrel goes off after ChainDelay. */
	virtual void TakeBlast(UPrimitiveComponent* Body, const FVector& Center, const float Radius, AActor* By) override;

	UFUNCTION(BlueprintPure, Category = "Evac|Barrel")
	bool IsExploded() const
	{
		return bExploded;
	}

	/** Whether the blast would reach that place. False once the barrel has blown up. */
	bool IsDangerTo(const FVector& Place) const;

	/** Whether the HUD asks a player at From to shoot the barrel: it clears a roadblock and has not blown up yet. */
	bool IsMarkedFrom(const FVector& From) const;

	/** Returns the location of the HUD marker above the barrel's lid, world space. */
	FVector GetMarkLocation() const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Broadcast on every machine, before the blast hurts anyone. */
	FSimpleMulticastDelegate OnExploded;

private:
	UFUNCTION()
	void OnRep_Exploded();

	UFUNCTION()
	void OnRammed(UPrimitiveComponent* Zone, AActor* Other, UPrimitiveComponent* OtherBody, int32 BodyIndex, bool bSweep,
		const FHitResult& Hit);

	/** Server only. Hurts everyone in the open, pushes loose objects, breaks the blocks and tells the clients. */
	void Explode();

	/** Removes the barrel on this machine. bSeen adds the flash and the sound; false for a player who came later. */
	void ApplyExploded(const bool bSeen);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Barrel", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Wider than the barrel itself, so that a fast vehicle sets it off before colliding with it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Barrel", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USphereComponent> RamZone;

	/** A vehicle faster than this sets the barrel off. */
	UPROPERTY(EditAnywhere, Category = "Evac|Barrel", meta = (AllowPrivateAccess = "true", ClampMin = "0", Units = "cm/s"))
	float RamSpeed = 250.f;

	/** Radius, damage, falloff, sound and effect of the blast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Barrel", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<const UEvacGrenadeDefinition> Blast;

	/** Scale of the blast effect, 1 for a grenade's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Barrel", meta = (AllowPrivateAccess = "true", ClampMin = "0.1"))
	float EffectScale = 1.f;

	/** The damage that sets it off. A rifle bullet does 20. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Barrel", meta = (AllowPrivateAccess = "true", ClampMin = "1"))
	float Strength = 20.f;

	/** Delay after another blast, so that a row of barrels goes off one after another. */
	UPROPERTY(EditAnywhere, Category = "Evac|Barrel", meta = (AllowPrivateAccess = "true", ClampMin = "0", Units = "s"))
	float ChainDelay = 0.18f;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Evac|Barrel", meta = (AllowPrivateAccess = "true"))
	TArray<TObjectPtr<AEvacBreakableBlock>> Roadblock;

	UPROPERTY(EditAnywhere, Category = "Evac|Barrel", meta = (AllowPrivateAccess = "true", ClampMin = "0", Units = "cm"))
	float MarkDistance = 9000.f;

	UPROPERTY(ReplicatedUsing = OnRep_Exploded)
	bool bExploded = false;

	/** Server time of the blast, s. A player who comes into range later finds the barrel gone, without the sound. */
	UPROPERTY(Replicated)
	double ExplodedAt = 0.0;

	float DamageTaken = 0.f;
	TWeakObjectPtr<AActor> StruckBy;

	/** Runs from the final hit to the blast. */
	FTimerHandle ChainTimerHandle;
};
