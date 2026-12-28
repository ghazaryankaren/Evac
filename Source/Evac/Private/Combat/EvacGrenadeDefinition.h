#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimMontage.h"
#include "Curves/CurveFloat.h"
#include "Engine/DataAsset.h"
#include "EvacGrenadeDefinition.generated.h"

class UMaterialInterface;
class UNiagaraSystem;
class USoundBase;
class UStaticMesh;

/** Also used for a barrel's blast, which ignores the throw settings. */
UCLASS(BlueprintType, Const)
class UEvacGrenadeDefinition final : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UAnimMontage* GetThrowMontage(const bool bRifleInHands) const
	{
		const bool bArmAlone = !bRifleInHands && IsValid(ArmThrowMontage);
		return bArmAlone ? ArmThrowMontage.Get() : ThrowMontage.Get();
	}

	bool IsThrowMontage(const UAnimMontage* Montage) const
	{
		return IsValid(Montage) && (Montage == ThrowMontage || Montage == ArmThrowMontage);
	}

	/** Aim is a control rotation. */
	FVector GetLaunchVelocity(const FRotator& Aim) const
	{
		// Limits the pitch so that the throw never goes straight up or down, degrees.
		constexpr float SteepestThrow = 80.f;
		// The control rotation's pitch is in 0 to 360, so normalize it first. Otherwise looking slightly down would throw the
		// grenade almost straight up.
		const float Pitch = FMath::Clamp(FRotator::NormalizeAxis(Aim.Pitch) + ThrowUpAngle, -SteepestThrow, SteepestThrow);
		return FRotator(Pitch, Aim.Yaw, 0.f).Vector() * ThrowSpeed;
	}

	float GetDamageAt(const float Distance) const
	{
		const FRichCurve* Curve = Falloff.GetRichCurveConst();
		const bool bHasCurve = Curve != nullptr && Curve->GetNumKeys() > 0;
		return GetDamageAt(Distance, Radius, MaxDamage, bHasCurve ? Curve : nullptr);
	}

	/** Curve maps the share of the radius to the share of the damage. If null, the damage falls off linearly. */
	static float GetDamageAt(const float Distance, const float BlastRadius, const float Damage, const FRichCurve* Curve)
	{
		if (BlastRadius <= 0.f || Distance >= BlastRadius)
		{
			return 0.f;
		}
		const float Share = FMath::Clamp(Distance / BlastRadius, 0.f, 1.f);
		const float Scale = Curve != nullptr ? Curve->Eval(Share) : 1.f - Share;
		return Damage * FMath::Clamp(Scale, 0.f, 1.f);
	}

	// Flight and bounce settings, shared by the thrown grenade and the arc shown before the throw.

	static constexpr float CollisionRadius = 5.f;

	/** Share of the speed into the surface that is returned by a bounce. */
	static constexpr float Bounciness = 0.35f;

	/** Share of the speed along the surface that is lost in a bounce. */
	static constexpr float Friction = 0.6f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Grenade")
	TObjectPtr<UStaticMesh> Mesh;

	/** Throw with a gun in the hands: an additive animation authored over the rifle pose. */
	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Throw")
	TObjectPtr<UAnimMontage> ThrowMontage;

	/**
	 * Throw with empty hands or a tool: a full pose on the throwing arm only, played through the arm slot of the body graph. The
	 * additive throw would bend a free arm behind the back.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Throw")
	TObjectPtr<UAnimMontage> ArmThrowMontage;

	/** Time in the throw when the hand lets go: where the throwing hand moves fastest. */
	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Throw")
	float ReleaseTime = 0.45f;

	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Throw")
	FName HandBone = TEXT("hand_l");

	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Throw")
	float ThrowSpeed = 1400.f;

	/** How far above the camera direction the grenade is thrown, degrees. */
	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Throw")
	float ThrowUpAngle = 12.f;

	/**
	 * Hand position at the release, relative to the center of the capsule: forward, right and up. The arc shown before the throw
	 * starts there.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Throw")
	FVector ReleaseOffset = FVector(75.f, -22.f, 22.f);

	/** One dash of the arc shown while the button is held: a cylinder 1 m high. */
	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Preview")
	TObjectPtr<UStaticMesh> PreviewMesh;

	/** If empty, PreviewMesh keeps its own material. */
	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Preview")
	TObjectPtr<UMaterialInterface> PreviewMaterial;

	/** Decal of the ring drawn where the grenade would explode. If empty, no ring is shown. */
	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Preview")
	TObjectPtr<UMaterialInterface> PreviewRing;

	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Throw")
	float Cooldown = 12.f;

	/** Time from the release to the blast. */
	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Blast")
	float Fuse = 2.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Grenade|Blast")
	float Radius = 500.f;

	/** Damage at the center. */
	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Blast")
	float MaxDamage = 100.f;

	/** Share of the damage taken by whoever caused the blast and by their team. 0 spares them, like a bullet does. */
	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Blast", meta = (ClampMin = "0", ClampMax = "1"))
	float OwnSideShare = 0.5f;

	/** Soot decal for the ground and for objects around the blast. If empty, the blast leaves no marks. */
	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Blast")
	TObjectPtr<UMaterialInterface> Scorch;

	/**
	 * X is the share of Radius, 0 at the center and 1 at the edge; Y is the share of MaxDamage. If empty, the damage falls off
	 * linearly. Stored in the grenade's data so that everything is tuned in one place.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Grenade|Blast")
	FRuntimeFloatCurve Falloff;

	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Blast")
	TObjectPtr<USoundBase> ExplosionSound;

	/** A random one plays, quieter for a slow bounce. */
	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Throw")
	TArray<TObjectPtr<USoundBase>> BounceSounds;

	UPROPERTY(EditDefaultsOnly, Category = "Grenade|Blast")
	TObjectPtr<UNiagaraSystem> ExplosionEffect;
};
