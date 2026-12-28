#pragma once

#include "CoreMinimal.h"
#include "Equipment/EvacInventory.h"
#include "GameFramework/Actor.h"
#include "EvacWeaponPickup.generated.h"

class AEvacSurvivorCharacter;
class UEvacInteractableComponent;
class UEvacWeaponDefinition;
class UMeshComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UWorld;

/** Start of a dropped weapon's fall. Every machine computes the fall from it. */
USTRUCT()
struct FEvacWeaponDrop
{
	GENERATED_BODY()

	/** Where the mesh was when the weapon was dropped, world space. */
	UPROPERTY()
	FTransform From;

	/** World time on the server, s. */
	UPROPERTY()
	double StartTime = 0.0;

	/** False for a weapon placed by the level designer. */
	UPROPERTY()
	bool bActive = false;
};

/**
 * A weapon on the floor, either placed by a level designer or dropped. The server decides where a dropped weapon lies. The short
 * fall is computed from the server's time, without physics, so it is the same on every machine. A dropped firearm carries rounds,
 * and a survivor who has the same one takes only those.
 */
UCLASS()
class AEvacWeaponPickup final : public AActor
{
	GENERATED_BODY()

public:
	AEvacWeaponPickup();

	/**
	 * Server only. Drops a weapon to the floor under From, the current world transform of its mesh in a hand or a holster. The
	 * search for the floor ignores Ignore, the character who dropped it. Null if the pickup could not be spawned.
	 */
	static AEvacWeaponPickup* DropWeapon(UWorld* World, const UEvacWeaponDefinition* Weapon, const FTransform& From,
		const AActor* Ignore, const FEvacWeaponRounds& Rounds);

	const UEvacWeaponDefinition* GetWeapon() const
	{
		return Weapon;
	}

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(const float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** Whether this is a dropped firearm, so its rounds can be taken. */
	bool IsLootFirearm() const;

	/** Whether rounds are left and the character has the same firearm and room for them. */
	bool CanTakeAmmo(const AEvacSurvivorCharacter* Character) const;

	/** Whether the character can take it, into a free place or by swapping another weapon. */
	bool CanTakeWeapon(const AEvacSurvivorCharacter* Character) const;

	/**
	 * Whether there are rounds here for a character: some are left and the character has the same firearm. bOutFull is set if the
	 * character has no room for more.
	 */
	bool HasRoundsFor(const AEvacSurvivorCharacter* InCharacter, bool& bOutFull) const;

	/** Returns the prompt for when taking this weapon would cost the character another one, empty otherwise. */
	FText GetSwapText(const AEvacSurvivorCharacter* Character) const;

	UFUNCTION()
	void OnRep_Weapon();

	UFUNCTION()
	void OnRep_LootRounds();

	UFUNCTION()
	void OnRep_Drop();

	/** Runs on every machine. Shows the weapon's mesh and sets the interactions that come with it. */
	void ApplyWeapon();

	/** Static mesh for a tool, skeletal mesh for a gun. */
	UMeshComponent* GetShownMesh() const;

	/**
	 * Runs on every machine. Places the mesh at its current point in the fall. At the end of the fall it lies on the floor and
	 * the tick stops.
	 */
	void UpdateDrop();

	/** Server only. */
	UFUNCTION()
	void OnInteractionCompleted(AEvacSurvivorCharacter* Character);

	/** Server only. */
	UFUNCTION()
	void OnAmmoTaken(AEvacSurvivorCharacter* Character);

	UPROPERTY(EditAnywhere, ReplicatedUsing = OnRep_Weapon, Category = "Evac|Pickup")
	TObjectPtr<const UEvacWeaponDefinition> Weapon;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Pickup")
	TObjectPtr<UStaticMeshComponent> StaticMesh;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Pickup")
	TObjectPtr<USkeletalMeshComponent> SkeletalMesh;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Pickup")
	TObjectPtr<UEvacInteractableComponent> Interactable;

	/** Takes only the rounds, for a survivor who has the same firearm. */
	UPROPERTY(VisibleAnywhere, Category = "Evac|Pickup")
	TObjectPtr<UEvacInteractableComponent> AmmoInteractable;

	/** Rounds left in a dropped firearm. Below 0: placed by the level designer, with the rounds of a new weapon. */
	UPROPERTY(ReplicatedUsing = OnRep_LootRounds)
	int32 LootRounds = -1;

	/** Server only. How many of them are in the magazine. */
	int32 LootMagazine = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Drop)
	FEvacWeaponDrop Drop;
};
