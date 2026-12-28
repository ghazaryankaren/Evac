#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacStrikeTarget.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/Actor.h"
#include "EvacBreakableBlock.generated.h"

class UGeometryCollection;
class UGeometryCollectionComponent;
class UNiagaraSystem;
class USoundBase;
class UStaticMeshComponent;

/** Replicated state of a broken block. */
USTRUCT()
struct FEvacBlockBreak
{
	GENERATED_BODY()

	/** The other fields are valid only when this is true. */
	UPROPERTY()
	bool bBroken = false;

	/** Where the last hit landed, world space. */
	UPROPERTY()
	FVector_NetQuantize Point = FVector::ZeroVector;

	/** Direction of the last hit. */
	UPROPERTY()
	FVector_NetQuantizeNormal Way = FVector::ForwardVector;

	/** Server time of the break, s. A player who comes into range later finds the block already broken. */
	UPROPERTY()
	double At = 0.0;
};

/**
 * A concrete block that the pickup's machine gun or a grenade can break (Chaos Destruction). It is cracked and striped, while
 * unbreakable blocks are plain.
 *
 * The server counts the damage and tells everyone once that the block broke; each machine throws the pieces on its own. The
 * pieces are cosmetic: characters, vehicles and the camera pass through them, so they may come to rest differently.
 */
UCLASS()
class AEvacBreakableBlock : public AActor, public IEvacStrikeTarget
{
	GENERATED_BODY()

public:
	AEvacBreakableBlock();

	/**
	 * Server only. Applies a hit. The block breaks when its Strength is used up.
	 *
	 * @param Damage How much the hit takes off the strength. 0 and below does nothing.
	 * @param Point Where the hit landed, world space.
	 * @param Way Direction of the hit, of any length.
	 */
	void TakeStrike(const float Damage, const FVector& Point, const FVector& Way);

	virtual void TakeBullet(const FHitResult& Hit, const FVector& Direction, const FEvacStrike::FBullet& Bullet) override;

	/** Breaks the block at once if the blast is close enough. */
	virtual void TakeBlast(UPrimitiveComponent* Body, const FVector& Center, const float Radius, AActor* By) override;

	UFUNCTION(BlueprintPure, Category = "Evac|Block")
	bool IsBroken() const
	{
		return Break.bBroken;
	}

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void OnRep_Break();

	/** Replaces the whole block with its pieces on this machine. bSeen lets the pieces fly; false for a player who came later. */
	void ApplyBreak(const bool bSeen);

	/** Creates the component for the pieces without registering it. Does nothing without Pieces. */
	void MakePieces();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Block", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> Whole;

	/** The same block in pieces, with the same pivot and size as the whole one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Block", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UGeometryCollection> Pieces;

	/** The damage that breaks the block. A machine gun bullet does 20. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Block", meta = (AllowPrivateAccess = "true", ClampMin = "1"))
	float Strength = 160.f;

	/** How fast the pieces fly along the hit and apart, cm/s. */
	UPROPERTY(EditAnywhere, Category = "Evac|Block", meta = (AllowPrivateAccess = "true", ClampMin = "0"))
	float ThrowSpeed = 260.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Block", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UNiagaraSystem> BreakEffect;

	/** 1 for the effect's own size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Block", meta = (AllowPrivateAccess = "true", ClampMin = "0.1"))
	float BreakEffectScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Block", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USoundBase> BreakSound;

	UPROPERTY(ReplicatedUsing = OnRep_Break)
	FEvacBlockBreak Break;

	/** The pieces on this machine, created at the start and registered when the block breaks. */
	UPROPERTY(Transient)
	TObjectPtr<UGeometryCollectionComponent> Flying;

	float DamageTaken = 0.f;

	/** Hides the whole block a moment after the pieces appear. */
	FTimerHandle PutAwayTimerHandle;
};
