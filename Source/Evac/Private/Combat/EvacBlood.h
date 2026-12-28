#pragma once

#include "CoreMinimal.h"
#include "EvacBlood.generated.h"

class AActor;
class UMaterialInterface;
class UNiagaraSystem;
class UWorld;
struct FHitResult;

/** Blood left by a wound. Shared by the shot cue and the turret. */
USTRUCT(BlueprintType)
struct FEvacBlood
{
	GENERATED_BODY()

	/**
	 * Whether a hit by Attacker wounds Target according to the damage rule: teammates and characters at the start of a dodge are
	 * not wounded. Call it where the cue starts. Only the server and the dodging player know about a dodge, which is enough,
	 * because enemies shoot at survivors on the server.
	 */
	static bool ShouldDrawBlood(const AActor* Attacker, const AActor* Target);

	/**
	 * Shows the spray and the stains of a hit on this machine. The spray goes along Normal; Direction, the hit's direction of
	 * travel, carries the blood to the wall behind. Both are unit vectors. The traces for a wall and a floor ignore Attacker.
	 */
	void Spill(UWorld* World, const AActor* Attacker, const FVector& Point, const FVector& Normal, const FVector& Direction) const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blood")
	bool bEnabled = true;

	/**
	 * Its Z axis points out of the wound, and its user parameter Scale receives SprayScale. It must finish on its own, which
	 * returns its component to the world's pool.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blood")
	TObjectPtr<UNiagaraSystem> Spray;

	/** 1 is the authored size of the system. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blood", meta = (ClampMin = "0.01"))
	float SprayScale = 0.35f;

	/** A random one goes on the wall or floor in the direction of the hit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blood|Stains")
	TArray<TObjectPtr<UMaterialInterface>> WallStains;

	/** A random one goes on the floor under the victim. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blood|Stains")
	TArray<TObjectPtr<UMaterialInterface>> FloorStains;

	/** Half the width of a stain, the smallest and the largest. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blood|Stains")
	FVector2D WallStainSize = FVector2D(14.0, 30.0);

	/** Half the width of a stain, the smallest and the largest. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blood|Stains")
	FVector2D FloorStainSize = FVector2D(10.0, 24.0);

	/** A wall within this distance behind the victim gets a stain. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blood|Stains", meta = (ClampMin = "0"))
	float WallReach = 200.f;

	/** A floor within this distance below the wound gets a stain. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blood|Stains", meta = (ClampMin = "0"))
	float FloorReach = 250.f;

	/** How long a stain stays before it starts fading over StainFade. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blood|Stains", meta = (ClampMin = "0.1"))
	float StainLife = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blood|Stains", meta = (ClampMin = "0.1"))
	float StainFade = 5.f;

	/** Per world, shared by all weapons. A new stain over the limit replaces the oldest one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blood|Stains", meta = (ClampMin = "0"))
	int32 MaxStains = 60;

private:
	/**
	 * Puts a random one of Materials on the surface, randomly rotated and attached so that it moves with the surface. Does
	 * nothing if Materials is empty. Size works as in WallStainSize.
	 */
	void SpawnStain(UWorld* World, const FHitResult& Surface, const TArray<TObjectPtr<UMaterialInterface>>& Materials,
		const FVector2D& Size) const;
};
