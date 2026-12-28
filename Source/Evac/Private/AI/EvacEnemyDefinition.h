#pragma once

#include "CoreMinimal.h"
#include "AI/EvacAIDefinition.h"
#include "EvacEnemyDefinition.generated.h"

class UEvacSurvivorDefinition;
class UEvacWeaponDefinition;

/** All enemies share one character class and one controller, so a new enemy type only takes a new asset. */
UCLASS(BlueprintType, Const)
class UEvacEnemyDefinition final : public UEvacAIDefinition
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Look, health, hit reactions and death. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<const UEvacSurvivorDefinition> Body;

	/** When set, each enemy gets a random one of these instead of Body. Their health and reactions should match those of Body. */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	TArray<TObjectPtr<const UEvacSurvivorDefinition>> BodyVariants;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<const UEvacWeaponDefinition> Weapon;

	/** An enemy that notices someone alerts every enemy within this radius. */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Senses")
	float AlarmRadius = 1500.f;

	/**
	 * An enemy notices a driven vehicle with its engine on within this distance, no matter which way it is looking, and runs to
	 * intercept it. Buildings hide the vehicle, street clutter does not, and there has to be a path to it. The enemy does not
	 * forget a vehicle within range, see FEvacVehicleRules. The actor tag EvacKeepsPost excludes a placed enemy. At 0, enemies
	 * notice vehicles only by sight and hearing, like people on foot.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Senses", meta = (ClampMin = "0.0", Units = "cm"))
	float VehicleNoticeRange = 10000.f;

	/**
	 * How far ahead of the vehicle the enemy may aim its run, in seconds of the vehicle's travel. Farther ahead, the road may
	 * bend.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Senses", meta = (ClampMin = "0.0", Units = "s"))
	float VehicleLeadTime = 4.f;

	/** Damage multiplier for the first hit on an enemy that has not noticed anyone. */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Combat")
	float UnawareDamageMultiplier = 2.f;

	/** Patrol points are picked on the navmesh within this distance of where the enemy started, cm. */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Patrol")
	float PatrolRadius = 600.f;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Patrol")
	float PatrolWait = 2.f;

	/** Patrol speed as a share of full stick input: below half the enemy walks, at 1 it runs. In a fight it always runs. */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Patrol", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float PatrolPace = 0.4f;

	/** A dropped tool can be picked up, a dropped firearm gives its ammo. */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Loot")
	bool bDropsWeapon = true;

	/** Rounds in the dropped firearm. The enemy itself never runs out of ammo. */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Loot", meta = (ClampMin = "0", EditCondition = "bDropsWeapon"))
	int32 LootRounds = 30;
};
