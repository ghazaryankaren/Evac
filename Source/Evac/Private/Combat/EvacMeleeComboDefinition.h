#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EvacMeleeComboDefinition.generated.h"

class UAnimMontage;

/** Times are in seconds of the hit montage at play rate 1. */
USTRUCT(BlueprintType)
struct FEvacMeleeHit
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Melee")
	TObjectPtr<UAnimMontage> Montage;

	/** Played after the swing if no next hit was queued. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Melee")
	TObjectPtr<UAnimMontage> RecoveryMontage;

	/** The weapon deals damage from here to HitEnd: the fast part of the swing, measured on the animation. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Melee")
	float HitStart = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Melee")
	float HitEnd = 0.f;

	/** A press from here on queues the next hit. Earlier presses are ignored, so mashing the button does not chain hits. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Melee")
	float ComboStart = 0.f;

	/** End of the swing: the next hit starts if it was queued, otherwise the recovery. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Melee")
	float Length = 0.f;
};

/** Tools with the same swing share one combo; each tool has its own damage and speed (UEvacWeaponDefinition). */
UCLASS(BlueprintType, Const)
class UEvacMeleeComboDefinition final : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/**
	 * Each press after a hit, except the last one, is sent to the server as its own event, and the engine provides six of them for games:
	 * GameCustom1 to GameCustom6.
	 */
	static constexpr int32 MaxHits = 7;

	/**
	 * What the server does when the player's machine reports that a press during one hit queued the next one. It goes by the hit
	 * the press belonged to and does not check the timing again: both its swing and the press are delayed by the one-way latency,
	 * so near the end of a swing jitter could assign the press to another hit.
	 */
	enum class EAskAction : uint8
	{
		/** The server is still on that hit: the next one follows when it ends. */
		AskNext,
		/** That hit is over and the recovery is playing: cut it and start the next hit now. */
		StartNext,
		/** The server has not reached that hit yet: keep the press until it starts. */
		Remember,
		/** The server is past that hit, or the combo has no such hit. */
		Ignore,
	};

	/**
	 * Whether a press Elapsed seconds after the start of Hit queues the next hit. Presses are accepted up to Grace after the end
	 * of the swing. A PlayRate of 0 or below counts as 1.
	 */
	static bool CanAcceptNextHit(const FEvacMeleeHit& Hit, const float Elapsed, const float PlayRate, const float Grace)
	{
		const float Rate = PlayRate > KINDA_SMALL_NUMBER ? PlayRate : 1.f;
		return Elapsed >= Hit.ComboStart / Rate && Elapsed <= Hit.Length / Rate + Grace;
	}

	/**
	 * Resolves a press that has just reached the server. AskedAfter is the index of the hit the press belonged to, ServerHit is
	 * the hit the server's combo is on. If bServerSwinging is false, the recovery is playing.
	 */
	static EAskAction ResolveAsk(const int32 AskedAfter, const int32 ServerHit, const bool bServerSwinging, const int32 NumHits)
	{
		if (AskedAfter < 0 || AskedAfter + 1 >= NumHits || AskedAfter < ServerHit)
		{
			return EAskAction::Ignore;
		}
		if (AskedAfter > ServerHit)
		{
			return EAskAction::Remember;
		}
		return bServerSwinging ? EAskAction::AskNext : EAskAction::StartNext;
	}

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, Category = "Melee")
	TArray<FEvacMeleeHit> Hits;

	/** The server looks for targets with a sphere swept this far forward from the attacker's chest. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Melee|Hits")
	float Reach = 150.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Melee|Hits")
	float Radius = 40.f;

	/** Height of the sphere above the character's center. */
	UPROPERTY(EditDefaultsOnly, Category = "Melee|Hits")
	float SweepHeight = 20.f;

	UPROPERTY(EditDefaultsOnly, Category = "Melee|Hits")
	float SweepInterval = 0.05f;

	/** How long after the end of a swing a press still queues the next hit, which then cuts the recovery short. */
	UPROPERTY(EditDefaultsOnly, Category = "Melee")
	float LateGrace = 0.25f;
};
