#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacBlood.h"
#include "GameplayCueNotify_Static.h"
#include "GameplayEffectTypes.h"
#include "EvacGameplayCueNotify_Shot.generated.h"

class AActor;
class UNiagaraSystem;
class UPackageMap;
class UScriptStruct;
class USoundBase;
class UWorld;

struct FEvacPelletEnd
{
	FVector_NetQuantize Point = FVector::ZeroVector;

	/** Zero for a miss. */
	FVector_NetQuantizeNormal Normal = FVector::ZeroVector;

	/** One of the UEvacGameplayCueNotify_Shot values from Missed to HitWounds. */
	uint8 Met = 0;
};

/**
 * End points of a shotgun's pellets, carried inside the shot's single cue. A separate cue per pellet would not get through: the
 * engine sends only a few unreliable multicasts of the same function per network update (net.MaxRPCPerNetUpdate) and drops the
 * rest. Cue parameters hold only one point, so the points travel in the effect context.
 */
USTRUCT()
struct FEvacPelletsContext : public FGameplayEffectContext
{
	GENERATED_BODY()

	virtual UScriptStruct* GetScriptStruct() const override
	{
		return StaticStruct();
	}
	virtual FGameplayEffectContext* Duplicate() const override
	{
		return new FEvacPelletsContext(*this);
	}
	virtual bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess) override;

	TArray<FEvacPelletEnd> Ends;
};

template <>
struct TStructOpsTypeTraits<FEvacPelletsContext> : public TStructOpsTypeTraitsBase2<FEvacPelletsContext>
{
	enum
	{
		WithNetSerializer = true,
		WithCopy = true
	};
};

/**
 * Visuals and sounds of one shot on every machine. The fire ability triggers the cue: it plays immediately on the shooter's
 * machine as a prediction, and the server sends it to the others.
 */
UCLASS()
class UEvacGameplayCueNotify_Shot : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	/** Hits holds one hit per pellet. */
	static FGameplayCueParameters MakeParameters(AActor* Shooter, const TConstArrayView<const FHitResult*> Hits);

	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

	// What the shot hit. Passed in the cue's RawMagnitude, which is a float.

	static constexpr float Missed = 0.f;

	/** Anything that is not a character. */
	static constexpr float HitWorld = 1.f;

	/** A character the shot does not wound: a teammate, or someone at the start of a dodge. */
	static constexpr float HitCharacter = 2.f;

	/** A character the shot wounds. Draws blood. */
	static constexpr float HitWounds = 3.f;

	/**
	 * At most this many pellets of one shot draw blood. Otherwise a close-range shotgun blast would leave a dozen stains in one
	 * spot.
	 */
	static constexpr int32 MaxBleedingPellets = 3;

private:
	/** Missed, HitWorld, HitCharacter or HitWounds. */
	static float GetWhatItMet(const AActor* Shooter, const FHitResult& Hit);

	/** Without bBleed, a wound shows no effect. */
	void ShowImpact(UWorld* World, AActor* Shooter, const FVector& Muzzle, const FEvacPelletEnd& End, const bool bBleed) const;

	/** Plays one sound for bodies and one for walls, no matter how many pellets hit them. */
	void ShowPellets(UWorld* World, AActor* Shooter, const FVector& Muzzle, const TConstArrayView<FEvacPelletEnd> Ends) const;

	/**
	 * Plays the whizby for each local player the shot flew past. A shot that ends at the player is an impact instead, and
	 * shooters do not hear their own shots whiz by.
	 */
	void PlayWhizbys(UWorld* World, const AActor* Shooter, const FVector& Start, const FVector& End) const;

	UPROPERTY(EditDefaultsOnly, Category = "Shot")
	TObjectPtr<UNiagaraSystem> MuzzleFlash;

	UPROPERTY(EditDefaultsOnly, Category = "Shot")
	TObjectPtr<UNiagaraSystem> Tracer;

	/** For anything that is not a character. */
	UPROPERTY(EditDefaultsOnly, Category = "Shot")
	TObjectPtr<UNiagaraSystem> WorldImpact;

	/** For a character the shot does not wound. */
	UPROPERTY(EditDefaultsOnly, Category = "Shot")
	TObjectPtr<UNiagaraSystem> CharacterImpact;

	/** For a character the shot wounds, instead of CharacterImpact. */
	UPROPERTY(EditDefaultsOnly, Category = "Shot")
	FEvacBlood Blood;

	/** Spawned at the weapon's ShellEject transform. */
	UPROPERTY(EditDefaultsOnly, Category = "Shot")
	TObjectPtr<UNiagaraSystem> ShellEject;

	/** Socket on the weapon's mesh. */
	UPROPERTY(EditDefaultsOnly, Category = "Shot")
	FName MuzzleSocket = TEXT("Muzzle");

	/** For a bullet hitting a wall, the ground or a vehicle. A random one plays. */
	UPROPERTY(EditDefaultsOnly, Category = "Shot|Sound")
	TArray<TObjectPtr<USoundBase>> WorldImpactSounds;

	UPROPERTY(EditDefaultsOnly, Category = "Shot|Sound")
	TArray<TObjectPtr<USoundBase>> CharacterImpactSounds;

	/** For someone else's bullet flying past. A random one plays. */
	UPROPERTY(EditDefaultsOnly, Category = "Shot|Sound")
	TArray<TObjectPtr<USoundBase>> WhizbySounds;

	/** A shot that passes a local player's head farther away than this makes no whizby. */
	UPROPERTY(EditDefaultsOnly, Category = "Shot|Sound")
	float WhizbyDistance = 300.f;
};
