#include "Combat/EvacShotRules.h"
#include "Equipment/EvacInventory.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace EvacInventoryTests
{
	UEvacWeaponDefinition* MakeTool()
	{
		return NewObject<UEvacWeaponDefinition>();
	}

	EEvacWeaponHold GetHoldFor(const EEvacAmmoType Type)
	{
		switch (Type)
		{
		case EEvacAmmoType::Pistol:
			return EEvacWeaponHold::Pistol;
		case EEvacAmmoType::Shells:
			return EEvacWeaponHold::Shotgun;
		default:
			return EEvacWeaponHold::Rifle;
		}
	}

	UEvacWeaponDefinition* MakeFirearm(const EEvacAmmoType Type, const int32 MagazineSize, const int32 StartingReserve,
		const int32 MaxReserve, const int32 RoundsPerBox)
	{
		UEvacWeaponDefinition* Weapon = NewObject<UEvacWeaponDefinition>();
		Weapon->Slot = EEvacWeaponSlot::Firearm;
		Weapon->AmmoType = Type;
		Weapon->Hold = GetHoldFor(Type);
		Weapon->MagazineSize = MagazineSize;
		Weapon->StartingReserve = StartingReserve;
		Weapon->MaxReserve = MaxReserve;
		Weapon->RoundsPerBox = RoundsPerBox;
		return Weapon;
	}

	/** Same as from a designer's pickup: a full magazine and the starting reserve. */
	void PutNew(FEvacInventory& Inventory, const int32 Place, const UEvacWeaponDefinition* Weapon)
	{
		if (!IsValid(Weapon))
		{
			return;
		}
		FEvacInventoryRules::Put(Inventory, Place, Weapon, FEvacInventoryRules::MakeNewRounds(Weapon));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacInventoryTakeTest, "Evac.Equipment.Inventory.Take",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacInventoryTakeTest::RunTest(const FString& Parameters)
{
	using namespace EvacInventoryTests;
	const UEvacWeaponDefinition* Hammer = MakeTool();
	const UEvacWeaponDefinition* Wrench = MakeTool();
	const UEvacWeaponDefinition* Rifle = MakeFirearm(EEvacAmmoType::Rifle, 30, 90, 180, 60);
	const UEvacWeaponDefinition* Pistol = MakeFirearm(EEvacAmmoType::Pistol, 12, 24, 72, 24);

	const UEvacWeaponDefinition* Shotgun = MakeFirearm(EEvacAmmoType::Shells, 6, 12, 24, 12);
	const UEvacWeaponDefinition* Carbine = MakeFirearm(EEvacAmmoType::Rifle, 20, 40, 120, 40);
	constexpr int32 PistolPlace = FEvacInventory::PistolPlace;
	constexpr int32 ToolPlace = FEvacInventory::ToolPlace;

	FEvacInventory Inventory;
	int32 Place = INDEX_NONE;
	TestTrue(TEXT("Nothing lies there: refused"), FEvacInventoryRules::ChooseHowToTake(Inventory, nullptr, Place) == EEvacTake::Refused);
	TestTrue(TEXT("A tool goes to the tool's place"),
		FEvacInventoryRules::ChooseHowToTake(Inventory, Hammer, Place) == EEvacTake::FreePlace && Place == ToolPlace);
	PutNew(Inventory, ToolPlace, Hammer);
	TestTrue(TEXT("The same hammer again: refused"), FEvacInventoryRules::ChooseHowToTake(Inventory, Hammer, Place) == EEvacTake::Refused);
	TestTrue(TEXT("Another tool: one for the other, the rest empty"),
		FEvacInventoryRules::ChooseHowToTake(Inventory, Wrench, Place) == EEvacTake::Swap && Place == ToolPlace);
	TestTrue(TEXT("The pistol has its own place"),
		FEvacInventoryRules::ChooseHowToTake(Inventory, Pistol, Place) == EEvacTake::FreePlace && Place == PistolPlace);
	TestTrue(TEXT("A long gun: the first side of the back"),
		FEvacInventoryRules::ChooseHowToTake(Inventory, Rifle, Place) == EEvacTake::FreePlace && Place == 0);
	PutNew(Inventory, 0, Rifle);
	TestTrue(TEXT("The second long gun: the other side"),
		FEvacInventoryRules::ChooseHowToTake(Inventory, Shotgun, Place) == EEvacTake::FreePlace && Place == 1);
	PutNew(Inventory, 1, Shotgun);

	TestTrue(TEXT("A third long gun, nothing was ever in hand: for the first"),
		FEvacInventoryRules::ChooseHowToTake(Inventory, Carbine, Place) == EEvacTake::Swap && Place == 0);
	FEvacInventoryRules::SetActive(Inventory, 1);
	TestTrue(TEXT("For the one in hand"), FEvacInventoryRules::ChooseHowToTake(Inventory, Carbine, Place) == EEvacTake::Swap && Place == 1);
	FEvacInventoryRules::SetActive(Inventory, INDEX_NONE);
	TestTrue(TEXT("Empty hands: for the one last in hand"),
		FEvacInventoryRules::ChooseHowToTake(Inventory, Carbine, Place) == EEvacTake::Swap && Place == 1);
	FEvacInventoryRules::SetActive(Inventory, ToolPlace);
	TestTrue(TEXT("The tool in hand stays: a long gun goes for a long gun"),
		FEvacInventoryRules::ChooseHowToTake(Inventory, Carbine, Place) == EEvacTake::Swap && Place == 0);
	TestTrue(TEXT("A second rifle: still refused"), FEvacInventoryRules::ChooseHowToTake(Inventory, Rifle, Place) == EEvacTake::Refused);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacInventoryWheelTest, "Evac.Equipment.Inventory.Wheel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacInventoryWheelTest::RunTest(const FString& Parameters)
{
	using namespace EvacInventoryTests;
	FEvacInventory Inventory;
	TestEqual(TEXT("Nothing carried"), FEvacInventoryRules::FindNextPlace(Inventory, 1), static_cast<int32>(INDEX_NONE));
	PutNew(Inventory, 0, MakeTool());
	TestEqual(TEXT("Empty hands: the first weapon"), FEvacInventoryRules::FindNextPlace(Inventory, 1), 0);
	FEvacInventoryRules::SetActive(Inventory, 0);
	TestEqual(TEXT("The only weapon is in hand: nothing to change to"),
		FEvacInventoryRules::FindNextPlace(Inventory, 1), static_cast<int32>(INDEX_NONE));
	PutNew(Inventory, 2, MakeTool());
	TestEqual(TEXT("Forward over the empty place"), FEvacInventoryRules::FindNextPlace(Inventory, 1), 2);
	TestEqual(TEXT("Back around the circle"), FEvacInventoryRules::FindNextPlace(Inventory, -1), 2);
	PutNew(Inventory, 1, MakeTool());
	TestEqual(TEXT("1 to 2"), FEvacInventoryRules::FindNextPlace(Inventory, 1), 1);
	TestEqual(TEXT("1 back to 3"), FEvacInventoryRules::FindNextPlace(Inventory, -1), 2);
	FEvacInventoryRules::SetActive(Inventory, 2);
	TestEqual(TEXT("3 to 1"), FEvacInventoryRules::FindNextPlace(Inventory, 1), 0);
	FEvacInventoryRules::SetActive(Inventory, INDEX_NONE);
	TestEqual(TEXT("Empty hands: the one last in hand"), FEvacInventoryRules::FindNextPlace(Inventory, 1), 2);
	FEvacInventoryRules::Remove(Inventory, 2);
	TestEqual(TEXT("That one is gone: the first weapon"), FEvacInventoryRules::FindNextPlace(Inventory, 1), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacInventoryHandTest, "Evac.Equipment.Inventory.RoundsOnSwitch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacInventoryHandTest::RunTest(const FString& Parameters)
{
	using namespace EvacInventoryTests;
	FEvacInventory Inventory;
	PutNew(Inventory, 0, MakeFirearm(EEvacAmmoType::Rifle, 30, 90, 180, 60));
	PutNew(Inventory, 1, MakeFirearm(EEvacAmmoType::Pistol, 12, 24, 72, 24));
	PutNew(Inventory, 2, MakeTool());
	int32 Magazine = -1;
	int32 Size = -1;
	int32 Spare = -1;
	FEvacInventoryRules::SetActive(Inventory, 0);
	FEvacInventoryRules::ReadHand(Inventory, Magazine, Size, Spare);
	TestTrue(TEXT("The rifle comes full"), Magazine == 30 && Size == 30 && Spare == 90);

	// Fire down to 7 rounds, switch to the pistol, then back: each weapon has its own count.
	FEvacInventoryRules::StoreHand(Inventory, 7, 60);
	FEvacInventoryRules::SetActive(Inventory, 1);
	FEvacInventoryRules::ReadHand(Inventory, Magazine, Size, Spare);
	TestTrue(TEXT("The pistol's own rounds"), Magazine == 12 && Size == 12 && Spare == 24);
	FEvacInventoryRules::StoreHand(Inventory, 0, 24);
	FEvacInventoryRules::SetActive(Inventory, 0);
	FEvacInventoryRules::ReadHand(Inventory, Magazine, Size, Spare);
	TestTrue(TEXT("The rifle as it was left"), Magazine == 7 && Size == 30 && Spare == 60);

	FEvacInventoryRules::SetActive(Inventory, 2);
	FEvacInventoryRules::ReadHand(Inventory, Magazine, Size, Spare);
	TestTrue(TEXT("A tool has none"), Magazine == 0 && Size == 0 && Spare == 0);
	FEvacInventoryRules::StoreHand(Inventory, 5, 5);
	FEvacInventoryRules::SetActive(Inventory, INDEX_NONE);
	FEvacInventoryRules::StoreHand(Inventory, 5, 5);
	TestTrue(TEXT("A tool and empty hands store nothing"), Inventory.Magazines[0] == 7 && Inventory.Magazines[1] == 0
		&& Inventory.Magazines[2] == 0
		&& FEvacInventoryRules::GetSpare(Inventory, EEvacAmmoType::None) == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacInventoryDropTest, "Evac.Equipment.Inventory.Drop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacInventoryDropTest::RunTest(const FString& Parameters)
{
	using namespace EvacInventoryTests;
	const UEvacWeaponDefinition* Rifle = MakeFirearm(EEvacAmmoType::Rifle, 30, 90, 180, 60);
	const UEvacWeaponDefinition* Carbine = MakeFirearm(EEvacAmmoType::Rifle, 20, 40, 120, 40);
	const UEvacWeaponDefinition* Shotgun = MakeFirearm(EEvacAmmoType::Shells, 6, 12, 24, 12);

	FEvacInventory Inventory;
	PutNew(Inventory, 0, Rifle);
	FEvacInventoryRules::SetActive(Inventory, 0);
	FEvacInventoryRules::StoreHand(Inventory, 23, 90);
	const FEvacWeaponRounds Dropped = FEvacInventoryRules::Remove(Inventory, 0);
	TestTrue(TEXT("The magazine and every spare round go with it, apart"), Dropped.Magazine == 23 && Dropped.Spare == 90);
	TestTrue(TEXT("Nothing is left, the hands are empty"), !IsValid(Inventory.GetWeapon(0)) && Inventory.Active == INDEX_NONE
		&& FEvacInventoryRules::GetSpare(Inventory, EEvacAmmoType::Rifle) == 0);
	// A dropped gun keeps its rounds.
	FEvacInventoryRules::Put(Inventory, 0, Rifle, Dropped);
	TestTrue(TEXT("Taken back: the magazine as it was, the spare rounds too"), Inventory.Magazines[0] == 23
		&& FEvacInventoryRules::GetSpare(Inventory, EEvacAmmoType::Rifle) == 90);

	// Two weapons of one type share the spare rounds: the first one dropped leaves them to the other.
	PutNew(Inventory, 1, Carbine);
	TestEqual(TEXT("The second one's spare rounds join the first one's"),
		FEvacInventoryRules::GetSpare(Inventory, EEvacAmmoType::Rifle), 130);
	PutNew(Inventory, 2, Shotgun);
	const FEvacWeaponRounds First = FEvacInventoryRules::Remove(Inventory, 0);
	TestTrue(TEXT("The rifle drops with its magazine only"), First.Magazine == 23 && First.Spare == 0);
	TestEqual(TEXT("The spare rounds stay for the other one"), FEvacInventoryRules::GetSpare(Inventory, EEvacAmmoType::Rifle), 130);
	const FEvacWeaponRounds Second = FEvacInventoryRules::Remove(Inventory, 1);
	TestTrue(TEXT("Then the other one takes them"), Second.Magazine == 20 && Second.Spare == 130);
	TestEqual(TEXT("The shells were not touched"), FEvacInventoryRules::GetSpare(Inventory, EEvacAmmoType::Shells), 12);
	TestEqual(TEXT("An empty place drops nothing"), FEvacInventoryRules::Remove(Inventory, 1).GetTotal(), 0);

	// A dead gunner's rifle with 30 rounds, and one with more than fit.
	FEvacInventoryRules::Put(Inventory, 0, Rifle, FEvacInventoryRules::MakeLootRounds(Rifle, 30));
	TestTrue(TEXT("One magazine, nothing spare"),
		Inventory.Magazines[0] == 30 && FEvacInventoryRules::GetSpare(Inventory, EEvacAmmoType::Rifle) == 0);
	FEvacInventoryRules::Remove(Inventory, 0);
	const int32 Left = FEvacInventoryRules::Put(Inventory, 0, Rifle, FEvacInventoryRules::MakeLootRounds(Rifle, 500));
	TestEqual(TEXT("Never above the limit of its type"), FEvacInventoryRules::GetSpare(Inventory, EEvacAmmoType::Rifle), 180);
	// 500 rounds: 30 in the magazine, 180 spare, the rest stays in the weapon on the floor.
	TestEqual(TEXT("The rounds that did not fit are told, not lost"), Left, 500 - 30 - 180);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacInventoryPlacesTest, "Evac.Equipment.Inventory.SwapPlaces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacInventoryPlacesTest::RunTest(const FString& Parameters)
{
	using namespace EvacInventoryTests;
	const UEvacWeaponDefinition* Rifle = MakeFirearm(EEvacAmmoType::Rifle, 30, 90, 180, 60);
	const UEvacWeaponDefinition* Shotgun = MakeFirearm(EEvacAmmoType::Shells, 6, 12, 24, 12);
	const UEvacWeaponDefinition* Hammer = MakeTool();
	FEvacInventory Inventory;
	PutNew(Inventory, 0, Rifle);
	PutNew(Inventory, 1, Shotgun);
	PutNew(Inventory, FEvacInventory::ToolPlace, Hammer);
	FEvacInventoryRules::SetActive(Inventory, 0);
	FEvacInventoryRules::SwapPlaces(Inventory, 0, 1);
	TestTrue(TEXT("The long guns changed sides, the magazines with them"), Inventory.GetWeapon(0) == Shotgun
		&& Inventory.GetWeapon(1) == Rifle
		&& Inventory.Magazines[0] == 6 && Inventory.Magazines[1] == 30);
	TestTrue(TEXT("The rifle is still in hand"), Inventory.GetInHand() == Rifle && Inventory.Active == 1 && Inventory.LastActive == 1);
	FEvacInventoryRules::Remove(Inventory, 0);
	FEvacInventoryRules::SwapPlaces(Inventory, 1, 0);
	TestTrue(TEXT("Into an empty place"), !IsValid(Inventory.GetWeapon(1)) && Inventory.GetWeapon(0) == Rifle && Inventory.Active == 0);
	FEvacInventoryRules::SwapPlaces(Inventory, 0, FEvacInventory::PistolPlace);
	FEvacInventoryRules::SwapPlaces(Inventory, 0, FEvacInventory::ToolPlace);
	TestTrue(TEXT("Not into a place of another kind"),
		Inventory.GetWeapon(0) == Rifle && Inventory.GetWeapon(FEvacInventory::ToolPlace) == Hammer);
	FEvacInventoryRules::SwapPlaces(Inventory, 0, FEvacInventory::NumPlaces);
	FEvacInventoryRules::SwapPlaces(Inventory, -1, 0);
	TestTrue(TEXT("A place that is not there: nothing happens"), Inventory.GetWeapon(0) == Rifle && Inventory.Active == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacInventoryPressTest, "Evac.Equipment.Inventory.Press",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacInventoryPressTest::RunTest(const FString& Parameters)
{
	using namespace EvacInventoryTests;
	FEvacInventory Inventory;
	TestFalse(TEXT("An empty place"), FEvacInventoryRules::CanPress(Inventory, 0, /*bHandsFree=*/ true));
	TestFalse(TEXT("A place that is not there"), FEvacInventoryRules::CanPress(Inventory, INDEX_NONE, /*bHandsFree=*/ true));
	PutNew(Inventory, 0, MakeFirearm(EEvacAmmoType::Rifle, 30, 90, 180, 60));
	PutNew(Inventory, FEvacInventory::ToolPlace, MakeTool());
	TestTrue(TEXT("Nothing in hand: takes the rifle"), FEvacInventoryRules::CanPress(Inventory, 0, /*bHandsFree=*/ true));
	TestFalse(TEXT("The gas can in hand: the rifle stays where it is"), FEvacInventoryRules::CanPress(Inventory, 0, /*bHandsFree=*/ false));
	FEvacInventoryRules::SetActive(Inventory, 0);
	TestTrue(TEXT("The rifle in hand: puts it away"), FEvacInventoryRules::CanPress(Inventory, 0, /*bHandsFree=*/ true));
	TestTrue(TEXT("and takes the tool in its place"),
		FEvacInventoryRules::CanPress(Inventory, FEvacInventory::ToolPlace, /*bHandsFree=*/ true));
	TestTrue(TEXT("Putting away needs no free hands"), FEvacInventoryRules::CanPress(Inventory, 0, /*bHandsFree=*/ false));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacInventoryBoxTest, "Evac.Equipment.Inventory.AmmoBox",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacInventoryBoxTest::RunTest(const FString& Parameters)
{
	using namespace EvacInventoryTests;
	const auto Spare = [](const FEvacInventory& Of, EEvacAmmoType Type)
	{
		return FEvacInventoryRules::GetSpare(Of, Type);
	};
	FEvacInventory Inventory;
	PutNew(Inventory, 0, MakeTool());
	TestTrue(TEXT("A tool alone: no firearm, not full"),
		!FEvacInventoryRules::HasFirearm(Inventory) && !FEvacInventoryRules::IsAmmoFull(Inventory));
	FEvacInventoryRules::AddBox(Inventory);
	TestEqual(TEXT("And a box gives it nothing"), Spare(Inventory, EEvacAmmoType::None), 0);

	PutNew(Inventory, 1, MakeFirearm(EEvacAmmoType::Rifle, 30, 90, 180, 60));
	PutNew(Inventory, 2, MakeFirearm(EEvacAmmoType::Shells, 6, 20, 24, 12));
	FEvacInventoryRules::AddBox(Inventory);
	TestTrue(TEXT("Every carried type gets its own number, up to its limit"), Spare(Inventory, EEvacAmmoType::Rifle) == 150
		&& Spare(Inventory, EEvacAmmoType::Shells) == 24);
	TestEqual(TEXT("A type nobody here shoots gets nothing"), Spare(Inventory, EEvacAmmoType::Pistol), 0);
	TestFalse(TEXT("One type is full, the other is not: the box can be taken"), FEvacInventoryRules::IsAmmoFull(Inventory));
	FEvacInventoryRules::AddBox(Inventory);
	TestTrue(TEXT("Both at their limits: full"),
		FEvacInventoryRules::IsAmmoFull(Inventory) && Spare(Inventory, EEvacAmmoType::Rifle) == 180);

	// Loot: what does not fit is returned and stays on the floor.
	FEvacInventoryRules::SetActive(Inventory, 1);
	FEvacInventoryRules::StoreHand(Inventory, 30, 170);
	TestEqual(TEXT("10 of 30 fit, 20 stay"), FEvacInventoryRules::AddSpare(Inventory, EEvacAmmoType::Rifle, 30), 20);

	// Two weapons of one type: one supply, the larger box, the larger limit.
	FEvacInventory Same;
	PutNew(Same, 0, MakeFirearm(EEvacAmmoType::Rifle, 30, 0, 180, 60));
	PutNew(Same, 1, MakeFirearm(EEvacAmmoType::Rifle, 20, 0, 120, 40));
	FEvacInventoryRules::AddBox(Same);
	TestEqual(TEXT("One box for both"), Spare(Same, EEvacAmmoType::Rifle), 60);
	TestEqual(TEXT("The larger limit"), FEvacInventoryRules::GetSpareLimit(Same, EEvacAmmoType::Rifle), 180);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacPelletsTest, "Evac.Combat.Shooting.Pellets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacPelletsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("A bullet is one hit"), FEvacShotRules::GetPelletsToCount(1, 1), 1);
	TestEqual(TEXT("Eight pellets, eight hits"), FEvacShotRules::GetPelletsToCount(8, 8), 8);
	TestEqual(TEXT("A report with more than the weapon throws is cut"), FEvacShotRules::GetPelletsToCount(50, 8), 8);
	TestEqual(TEXT("An empty report hurts nobody"), FEvacShotRules::GetPelletsToCount(0, 8), 0);
	TestEqual(TEXT("Wrong data still fires one bullet"), FEvacShotRules::GetPelletsToCount(1, 0), 1);
	UEvacWeaponDefinition* Weapon = NewObject<UEvacWeaponDefinition>();
	Weapon->PelletSpread = 4.f;
	TestEqual(TEXT("A single bullet has no pellets' cone"), Weapon->GetPelletCone(), 0.f);
	Weapon->Pellets = 8;
	TestEqual(TEXT("Pellets widen the crosshair by theirs"), Weapon->GetPelletCone(), 4.f);
	return true;
}

#endif
