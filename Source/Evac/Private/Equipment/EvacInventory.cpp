#include "Equipment/EvacInventory.h"

#include "Combat/EvacShotRules.h"

static_assert(static_cast<int32>(EEvacAmmoType::Shells) + 1 == FEvacInventory::NumAmmoTypes, "One spare count per ammo type");

bool FEvacInventoryRules::CanFit(const int32 Place, const EEvacWeaponHold Hold)
{
	switch (Hold)
	{
	case EEvacWeaponHold::Pistol:
		return Place == FEvacInventory::PistolPlace;
	case EEvacWeaponHold::Tool:
		return Place == FEvacInventory::ToolPlace;
	default:
		return Place == FEvacInventory::FirstLongGunPlace || Place == FEvacInventory::SecondLongGunPlace;
	}
}

int32 FEvacInventoryRules::FindWeapon(const FEvacInventory& Inventory, const UEvacWeaponDefinition* Weapon)
{
	for (int32 Place = 0; IsValid(Weapon) && Place < FEvacInventory::NumPlaces; ++Place)
	{
		if (Inventory.Weapons[Place] == Weapon)
		{
			return Place;
		}
	}
	return INDEX_NONE;
}

int32 FEvacInventoryRules::FindKind(const FEvacInventory& Inventory, const EEvacWeaponSlot Kind)
{
	for (int32 Place = 0; Place < FEvacInventory::NumPlaces; ++Place)
	{
		if (IsValid(Inventory.Weapons[Place]) && Inventory.Weapons[Place]->Slot == Kind)
		{
			return Place;
		}
	}
	return INDEX_NONE;
}

EEvacTake FEvacInventoryRules::ChooseHowToTake(const FEvacInventory& InInventory, const UEvacWeaponDefinition* InWeapon, int32& OutPlace)
{
	OutPlace = INDEX_NONE;
	if (!IsValid(InWeapon) || FindWeapon(InInventory, InWeapon) != INDEX_NONE)
	{
		return EEvacTake::Refused;
	}
	for (int32 Place = 0; Place < FEvacInventory::NumPlaces; ++Place)
	{
		if (CanFit(Place, InWeapon->Hold) && !IsValid(InInventory.Weapons[Place]))
		{
			OutPlace = Place;
			return EEvacTake::FreePlace;
		}
	}
	// Which of the two long guns is replaced: the one in hand, then the one last in hand, then the first.
	for (const int32 Place :
		{ InInventory.Active, InInventory.LastActive, FEvacInventory::FirstLongGunPlace, FEvacInventory::SecondLongGunPlace,
			FEvacInventory::PistolPlace, FEvacInventory::ToolPlace })
	{
		if (FEvacInventory::IsPlace(Place) && CanFit(Place, InWeapon->Hold))
		{
			OutPlace = Place;
			break;
		}
	}
	return EEvacTake::Swap;
}

int32 FEvacInventoryRules::FindNextPlace(const FEvacInventory& Inventory, const int32 Step)
{
	if (!IsValid(Inventory.GetInHand()))
	{
		if (IsValid(Inventory.GetWeapon(Inventory.LastActive)))
		{
			return Inventory.LastActive;
		}
		for (int32 Place = 0; Place < FEvacInventory::NumPlaces; ++Place)
		{
			if (IsValid(Inventory.Weapons[Place]))
			{
				return Place;
			}
		}
		return INDEX_NONE;
	}
	const int32 Direction = Step < 0 ? -1 : 1;
	for (int32 Offset = 1; Offset < FEvacInventory::NumPlaces; ++Offset)
	{
		const int32 Place = (Inventory.Active + Direction * Offset + FEvacInventory::NumPlaces) % FEvacInventory::NumPlaces;
		if (IsValid(Inventory.Weapons[Place]))
		{
			return Place;
		}
	}
	return INDEX_NONE;
}

bool FEvacInventoryRules::CanPress(const FEvacInventory& Inventory, const int32 Place, const bool bHandsFree)
{
	return IsValid(Inventory.GetWeapon(Place)) && (Place == Inventory.Active || bHandsFree);
}

void FEvacInventoryRules::SetActive(FEvacInventory& OutInventory, const int32 InPlace)
{
	OutInventory.Active = IsValid(OutInventory.GetWeapon(InPlace)) ? InPlace : INDEX_NONE;
	if (OutInventory.Active != INDEX_NONE)
	{
		OutInventory.LastActive = OutInventory.Active;
	}
}

FEvacWeaponRounds FEvacInventoryRules::MakeNewRounds(const UEvacWeaponDefinition* Weapon)
{
	FEvacWeaponRounds Rounds;
	if (IsValid(Weapon) && Weapon->IsFirearm())
	{
		Rounds.Magazine = Weapon->MagazineSize;
		Rounds.Spare = Weapon->StartingReserve;
	}
	return Rounds;
}

FEvacWeaponRounds FEvacInventoryRules::MakeLootRounds(const UEvacWeaponDefinition* Weapon, const int32 Rounds)
{
	FEvacWeaponRounds Split;
	if (IsValid(Weapon) && Weapon->IsFirearm())
	{
		FEvacShotRules::SplitLootRounds(Rounds, Weapon->MagazineSize, Split.Magazine, Split.Spare);
	}
	return Split;
}

int32 FEvacInventoryRules::Put(FEvacInventory& OutInventory, const int32 InPlace, const UEvacWeaponDefinition* InWeapon,
	const FEvacWeaponRounds& InRounds)
{
	if (!IsValid(InWeapon) || !FEvacInventory::IsPlace(InPlace))
	{
		return 0;
	}
	OutInventory.Weapons[InPlace] = InWeapon;
	OutInventory.Magazines[InPlace] = 0;
	if (!InWeapon->IsFirearm())
	{
		return 0;
	}
	OutInventory.Magazines[InPlace] = FMath::Clamp(InRounds.Magazine, 0, InWeapon->MagazineSize);
	return AddSpare(OutInventory, InWeapon->AmmoType, InRounds.Spare);
}

FEvacWeaponRounds FEvacInventoryRules::Remove(FEvacInventory& OutInventory, const int32 InPlace)
{
	const UEvacWeaponDefinition* Weapon = OutInventory.GetWeapon(InPlace);
	FEvacWeaponRounds Rounds;
	if (!IsValid(Weapon))
	{
		return Rounds;
	}
	const int32 Magazine = OutInventory.Magazines[InPlace];
	OutInventory.Weapons[InPlace] = nullptr;
	OutInventory.Magazines[InPlace] = 0;
	if (OutInventory.Active == InPlace)
	{
		OutInventory.Active = INDEX_NONE;
	}
	if (!Weapon->IsFirearm())
	{
		return Rounds;
	}
	Rounds.Magazine = FMath::Max(0, Magazine);
	int32& SpareRounds = OutInventory.Spare[static_cast<int32>(Weapon->AmmoType)];
	for (const TObjectPtr<const UEvacWeaponDefinition>& Other : OutInventory.Weapons)
	{
		if (IsValid(Other) && Other->IsFirearm() && Other->AmmoType == Weapon->AmmoType)
		{
			return Rounds;
		}
	}
	Rounds.Spare = FMath::Max(0, SpareRounds);
	SpareRounds = 0;
	return Rounds;
}

void FEvacInventoryRules::SwapPlaces(FEvacInventory& OutInventory, const int32 InFirst, const int32 InSecond)
{
	if (InFirst == InSecond || !FEvacInventory::IsPlace(InFirst) || !FEvacInventory::IsPlace(InSecond))
	{
		return;
	}
	const UEvacWeaponDefinition* FirstWeapon = OutInventory.Weapons[InFirst];
	const UEvacWeaponDefinition* SecondWeapon = OutInventory.Weapons[InSecond];
	const bool bFirstFits = !IsValid(FirstWeapon) || CanFit(InSecond, FirstWeapon->Hold);
	const bool bSecondFits = !IsValid(SecondWeapon) || CanFit(InFirst, SecondWeapon->Hold);
	if (!bFirstFits || !bSecondFits)
	{
		return;
	}
	Swap(OutInventory.Weapons[InFirst], OutInventory.Weapons[InSecond]);
	Swap(OutInventory.Magazines[InFirst], OutInventory.Magazines[InSecond]);
	for (int32* Followed : { &OutInventory.Active, &OutInventory.LastActive })
	{
		if (*Followed == InFirst)
		{
			*Followed = InSecond;
		}
		else if (*Followed == InSecond)
		{
			*Followed = InFirst;
		}
	}
}

void FEvacInventoryRules::ReadHand(const FEvacInventory& InInventory, int32& OutMagazine, int32& OutMagazineSize, int32& OutSpare)
{
	const UEvacWeaponDefinition* InHand = InInventory.GetInHand();
	const bool bFirearm = IsValid(InHand) && InHand->IsFirearm();
	OutMagazine = bFirearm ? InInventory.Magazines[InInventory.Active] : 0;
	OutMagazineSize = bFirearm ? InHand->MagazineSize : 0;
	OutSpare = bFirearm ? GetSpare(InInventory, InHand->AmmoType) : 0;
}

void FEvacInventoryRules::StoreHand(FEvacInventory& OutInventory, const int32 InMagazine, const int32 InSpareRounds)
{
	const UEvacWeaponDefinition* InHand = OutInventory.GetInHand();
	if (IsValid(InHand) && InHand->IsFirearm())
	{
		OutInventory.Magazines[OutInventory.Active] = FMath::Max(0, InMagazine);
		OutInventory.Spare[static_cast<int32>(InHand->AmmoType)] = FMath::Max(0, InSpareRounds);
	}
}

int32 FEvacInventoryRules::GetSpare(const FEvacInventory& Inventory, const EEvacAmmoType Type)
{
	return Inventory.Spare[static_cast<int32>(Type)];
}

int32 FEvacInventoryRules::GetSpareLimit(const FEvacInventory& Inventory, const EEvacAmmoType Type)
{
	int32 Limit = 0;
	for (const TObjectPtr<const UEvacWeaponDefinition>& Weapon : Inventory.Weapons)
	{
		if (IsValid(Weapon) && Weapon->IsFirearm() && Weapon->AmmoType == Type)
		{
			Limit = FMath::Max(Limit, Weapon->MaxReserve);
		}
	}
	return Limit;
}

int32 FEvacInventoryRules::AddSpare(FEvacInventory& OutInventory, const EEvacAmmoType InType, const int32 InRounds)
{
	int32& SpareRounds = OutInventory.Spare[static_cast<int32>(InType)];
	const int32 Limit = GetSpareLimit(OutInventory, InType);
	const int32 Left = FEvacShotRules::GetLootLeftAfterTaking(SpareRounds, InRounds, Limit);
	SpareRounds = FEvacShotRules::GetSpareAfterBox(SpareRounds, InRounds, Limit);
	return Left;
}

void FEvacInventoryRules::AddBox(FEvacInventory& OutInventory)
{
	for (int32 Type = 0; Type < FEvacInventory::NumAmmoTypes; ++Type)
	{
		// Two weapons of the same type share one supply, so add the larger of their two boxes once.
		int32 Box = 0;
		for (const TObjectPtr<const UEvacWeaponDefinition>& Weapon : OutInventory.Weapons)
		{
			if (IsValid(Weapon) && Weapon->IsFirearm() && static_cast<int32>(Weapon->AmmoType) == Type)
			{
				Box = FMath::Max(Box, Weapon->RoundsPerBox);
			}
		}
		if (Box > 0)
		{
			AddSpare(OutInventory, static_cast<EEvacAmmoType>(Type), Box);
		}
	}
}

bool FEvacInventoryRules::IsAmmoFull(const FEvacInventory& Inventory)
{
	bool bAnyFirearm = false;
	for (const TObjectPtr<const UEvacWeaponDefinition>& Weapon : Inventory.Weapons)
	{
		if (IsValid(Weapon) && Weapon->IsFirearm())
		{
			bAnyFirearm = true;
			if (GetSpare(Inventory, Weapon->AmmoType) < GetSpareLimit(Inventory, Weapon->AmmoType))
			{
				return false;
			}
		}
	}
	return bAnyFirearm;
}
