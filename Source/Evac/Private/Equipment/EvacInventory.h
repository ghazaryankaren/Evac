#pragma once

#include "CoreMinimal.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "EvacInventory.generated.h"

enum class EEvacTake : uint8
{
	/** The same weapon is already carried. */
	Refused,
	FreePlace,
	/**
	 * Every place for its kind is taken. One of those weapons is dropped, the one in hand first, and this one takes its place.
	 */
	Swap,
};

struct FEvacWeaponRounds
{
	int32 GetTotal() const
	{
		return Magazine + Spare;
	}

	int32 Magazine = 0;
	int32 Spare = 0;
};

/** Owned by UEvacEquipmentComponent and changed through FEvacInventoryRules. */
USTRUCT()
struct FEvacInventory
{
	GENERATED_BODY()

	static bool IsPlace(const int32 Place)
	{
		return Place >= 0 && Place < NumPlaces;
	}

	/** Null for an empty or an invalid place. */
	const UEvacWeaponDefinition* GetWeapon(const int32 Place) const
	{
		return IsPlace(Place) ? Weapons[Place].Get() : nullptr;
	}

	/** Null with empty hands. */
	const UEvacWeaponDefinition* GetInHand() const
	{
		return GetWeapon(Active);
	}

	static constexpr int32 NumPlaces = 4;
	static constexpr int32 FirstLongGunPlace = 0;
	static constexpr int32 SecondLongGunPlace = 1;
	static constexpr int32 PistolPlace = 2;
	static constexpr int32 ToolPlace = 3;

	/** Number of values in EEvacAmmoType, each with its own count of spare rounds. */
	static constexpr int32 NumAmmoTypes = 4;

	/** Null for an empty place. */
	UPROPERTY()
	TObjectPtr<const UEvacWeaponDefinition> Weapons[NumPlaces];

	UPROPERTY()
	int32 Magazines[NumPlaces] = {};

	UPROPERTY()
	int32 Spare[NumAmmoTypes] = {};

	/** INDEX_NONE with empty hands. */
	UPROPERTY()
	int32 Active = INDEX_NONE;

	/** The place whose weapon was in hand last, or still is. */
	UPROPERTY()
	int32 LastActive = INDEX_NONE;
};

/** Plain functions, so that the server and the predicting machine run the same rules. */
struct FEvacInventoryRules
{
	static bool CanFit(const int32 Place, const EEvacWeaponHold Hold);

	/** Returns the place of exactly this weapon, INDEX_NONE if it is not carried. */
	static int32 FindWeapon(const FEvacInventory& Inventory, const UEvacWeaponDefinition* Weapon);

	/** Returns the first such place, INDEX_NONE for none. */
	static int32 FindKind(const FEvacInventory& Inventory, const EEvacWeaponSlot Kind);

	/** Returns what taking the weapon would do. OutPlace is the place it would go to, INDEX_NONE if refused. */
	static EEvacTake ChooseHowToTake(const FEvacInventory& InInventory, const UEvacWeaponDefinition* InWeapon, int32& OutPlace);

	/**
	 * Returns the place of the next weapon around the circle, forward for a Step of 0 or more and backward for a negative one.
	 * With empty hands, the weapon that was in hand last, or else the first one. INDEX_NONE when there is no other weapon.
	 */
	static int32 FindNextPlace(const FEvacInventory& Inventory, const int32 Step);

	/** Whether pressing a place does anything: it holsters the weapon in hand or, with free hands, draws another one. */
	static bool CanPress(const FEvacInventory& Inventory, const int32 Place, const bool bHandsFree);

	/** An empty place or INDEX_NONE empties the hands. */
	static void SetActive(FEvacInventory& OutInventory, const int32 InPlace);

	/** Returns the rounds of a new weapon: a full magazine and its StartingReserve. None for a tool. */
	static FEvacWeaponRounds MakeNewRounds(const UEvacWeaponDefinition* Weapon);

	/** Splits a firearm's total round count: the magazine first, the rest as spare. */
	static FEvacWeaponRounds MakeLootRounds(const UEvacWeaponDefinition* Weapon, const int32 Rounds);

	/**
	 * Puts a weapon into an empty place with InRounds: the magazine as is, the spare rounds up to the limit for their type. Does
	 * nothing for a null weapon. Returns the spare rounds that did not fit.
	 */
	static int32 Put(FEvacInventory& OutInventory, const int32 InPlace, const UEvacWeaponDefinition* InWeapon,
		const FEvacWeaponRounds& InRounds);

	/**
	 * Takes the weapon out of a place and returns the rounds that go with it: its magazine and all spare rounds of its type. The
	 * spare rounds stay if another carried weapon uses them too. Empties the hands if the weapon was in hand.
	 */
	static FEvacWeaponRounds Remove(FEvacInventory& OutInventory, const int32 InPlace);

	/**
	 * Swaps the contents of two places. The weapon in hand stays in hand. One place may be empty. Does nothing if either weapon
	 * does not belong in the other place.
	 */
	static void SwapPlaces(FEvacInventory& OutInventory, const int32 InFirst, const int32 InSecond);

	/** Reads the rounds of the weapon in hand, zeros without a firearm. OutSpare is the spare rounds of its ammo type. */
	static void ReadHand(const FEvacInventory& InInventory, int32& OutMagazine, int32& OutMagazineSize, int32& OutSpare);

	/** Writes the magazine and the spare rounds of the weapon in hand. Does nothing without a firearm in hand. */
	static void StoreHand(FEvacInventory& OutInventory, const int32 InMagazine, const int32 InSpareRounds);

	static int32 GetSpare(const FEvacInventory& Inventory, const EEvacAmmoType Type);

	/** Returns the maximum spare rounds of a type: the largest MaxReserve of the carried firearms that use it, 0 for none. */
	static int32 GetSpareLimit(const FEvacInventory& Inventory, const EEvacAmmoType Type);

	/** Adds rounds up to the limit and returns those that did not fit. */
	static int32 AddSpare(FEvacInventory& OutInventory, const EEvacAmmoType InType, const int32 InRounds);

	/** Adds an ammo box: RoundsPerBox for every type that the survivor carries a firearm for. */
	static void AddBox(FEvacInventory& OutInventory);

	static bool HasFirearm(const FEvacInventory& Inventory)
	{
		return FindKind(Inventory, EEvacWeaponSlot::Firearm) != INDEX_NONE;
	}

	/** Whether the spare rounds of every carried type are at their limit. False without a firearm. */
	static bool IsAmmoFull(const FEvacInventory& Inventory);
};
