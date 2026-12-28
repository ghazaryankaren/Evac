#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacCombatTypes.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "EvacDamageLibrary.generated.h"

class AActor;

/**
 * The only way to damage a character: every bullet, melee hit and blast goes through ApplyDamage, so one rule applies to all of
 * them.
 */
UCLASS()
class UEvacDamageLibrary final : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Damages Target with one hit. Returns whether the target lost any health. It loses none if the damage rule spares it, the
	 * match is over or it is inside the helicopter.
	 *
	 * @param Source The attacker, or the damaging object itself if nobody is behind it.
	 * @param Damage Damage before the damage rule is applied, above 0.
	 * @param Hit Where the target was hit; its trace start tells which side the hit came from. May be empty.
	 * @param OwnSideShare Share of the damage that the attacker's own team takes, 0 to 1.
	 * @param Kind Tag that the damage effect carries, such as Damage.Melee. Empty for a hit that nobody has to tell apart.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Evac|Combat")
	static bool ApplyDamage(AActor* Source, AActor* Target, float Damage, const FHitResult& Hit, float OwnSideShare = 0.f,
		FGameplayTag Kind = FGameplayTag());

	/** Returns false for an actor that is not a character: it is on no team, so anyone can damage it. */
	static bool TryGetTeam(const AActor* InActor, EEvacTeam& OutTeam);
};
