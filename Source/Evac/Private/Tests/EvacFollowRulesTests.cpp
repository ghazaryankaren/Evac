#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacInventory.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace EvacFollowRulesTests
{
	/** The owner's machine and the server agree: a rifle in hand at place 0, a pistol holstered at place 2. */
	struct FAgreed
	{
		FAgreed()
		{
			// The rules tell weapons apart only by the object.
			const UEvacWeaponDefinition* Rifle = NewObject<UEvacWeaponDefinition>();
			const UEvacWeaponDefinition* Pistol = NewObject<UEvacWeaponDefinition>();
			Own.Weapons[0] = Rifle;
			Own.Weapons[PistolPlace] = Pistol;
			Own.Active = 0;
			Own.LastActive = 0;
			Own.Magazines[0] = 30;
			Own.Magazines[PistolPlace] = 12;
			Own.Spare[RifleType] = 90;
			Carried.Weapons[0] = Rifle;
			Carried.Weapons[PistolPlace] = Pistol;
			Carried.Active = 0;
			Carried.LastActive = 0;
			Rounds.Magazines[0] = 30;
			Rounds.Magazines[PistolPlace] = 12;
			Rounds.Spare[RifleType] = 90;
			Followed = Rounds;
		}

		/** Unset for a state that is skipped. */
		TOptional<EEvacFollow> Choose(const TOptional<uint8>& AwaitedRequest) const
		{
			return FEvacFollowRules::Choose(AwaitedRequest, Own, Carried, Rounds, Followed);
		}

		/** Same as on the owner's machine: the result of Choose is passed to Follow. Unset for a state that is skipped. */
		TOptional<FEvacInventory> Follow(const TOptional<uint8>& AwaitedRequest) const
		{
			const TOptional<EEvacFollow> How = Choose(AwaitedRequest);
			if (!How.IsSet())
			{
				return {};
			}
			return FEvacFollowRules::Follow(Own, Carried, Rounds, Followed, How.GetValue());
		}

		static constexpr int32 PistolPlace = FEvacInventory::PistolPlace;
		static constexpr int32 RifleType = static_cast<int32>(EEvacAmmoType::Rifle);

		FEvacInventory Own;
		FEvacCarriedWeapons Carried;
		FEvacCarriedRounds Rounds;
		FEvacCarriedRounds Followed;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacFollowChooseTest, "Evac.Equipment.Follow.Choose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacFollowChooseTest::RunTest(const FString& Parameters)
{
	using namespace EvacFollowRulesTests;
	const TOptional<uint8> NotAwaited;
	FAgreed Case;
	Case.Rounds.Answered = 4;
	TestTrue(TEXT("A state older than the request waits for the answer"), !Case.Choose(5).IsSet());
	Case.Rounds.Answered = 5;
	TestTrue(TEXT("The answer takes everything"), Case.Choose(5) == EEvacFollow::Everything);
	Case.Rounds.Answered = 255;
	TestTrue(TEXT("Request numbers wrap: 255 does not answer 0"), !Case.Choose(0).IsSet());
	Case.Rounds.Answered = 0;
	TestTrue(TEXT("The answer to 0 after 255"), Case.Choose(0) == EEvacFollow::Everything);

	TestTrue(TEXT("Nothing awaited, the same hands: only what changed"), Case.Choose(NotAwaited) == EEvacFollow::Changed);
	++Case.Rounds.Correction;
	TestTrue(TEXT("A correction takes everything"), Case.Choose(NotAwaited) == EEvacFollow::Everything);
	Case.Followed.Correction = Case.Rounds.Correction;
	Case.Carried.Active = INDEX_NONE;
	TestTrue(TEXT("Another place in hand takes everything"), Case.Choose(NotAwaited) == EEvacFollow::Everything);
	Case.Carried.Active = 0;
	Case.Carried.LastActive = FAgreed::PistolPlace;
	TestTrue(TEXT("Another place last in hand takes everything"), Case.Choose(NotAwaited) == EEvacFollow::Everything);
	Case.Carried.LastActive = 0;
	Case.Carried.Weapons[FAgreed::PistolPlace] = NewObject<UEvacWeaponDefinition>();
	TestTrue(TEXT("Another weapon takes everything"), Case.Choose(NotAwaited) == EEvacFollow::Everything);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacFollowPredictionTest, "Evac.Equipment.Follow.Prediction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacFollowPredictionTest::RunTest(const FString& Parameters)
{
	using namespace EvacFollowRulesTests;
	// The owner has drawn the pistol with request number 5. The server has answered 4 and still holds the rifle.
	FAgreed Case;
	Case.Own.Active = FAgreed::PistolPlace;
	Case.Own.LastActive = FAgreed::PistolPlace;
	Case.Rounds.Answered = 4;
	TestTrue(TEXT("Other hands in an older state do not undo the prediction"), !Case.Choose(5).IsSet());
	TestFalse(TEXT("Nothing is taken from a state that is skipped"), Case.Follow(5).IsSet());
	++Case.Rounds.Correction;
	TestTrue(TEXT("Nor does a correction in an older state"), !Case.Choose(5).IsSet());
	Case.Carried.Weapons[0] = nullptr;
	TestTrue(TEXT("Nor another weapon in an older state"), !Case.Choose(5).IsSet());
	Case.Rounds.Answered = 5;
	TestTrue(TEXT("The answer takes everything, whatever the hands"), Case.Choose(5) == EEvacFollow::Everything);

	TestEqual(TEXT("The number after 4"), static_cast<int32>(FEvacFollowRules::GetNextRequest(4)), 5);
	TestEqual(TEXT("The number after 255 is 0"), static_cast<int32>(FEvacFollowRules::GetNextRequest(255)), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacFollowShotsTest, "Evac.Equipment.Follow.Shots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacFollowShotsTest::RunTest(const FString& Parameters)
{
	constexpr int16 LargestKey = TNumericLimits<int16>::Max();
	TestFalse(TEXT("Before the server's first shot nothing is counted"), FEvacFollowRules::IsShotCounted(1, 0));
	TestTrue(TEXT("The server's last shot is counted"), FEvacFollowRules::IsShotCounted(178, 178));
	TestTrue(TEXT("So is one before it, though its own answer is late"), FEvacFollowRules::IsShotCounted(177, 178));
	TestFalse(TEXT("The next one is not"), FEvacFollowRules::IsShotCounted(179, 178));
	TestTrue(TEXT("Keys wrap: the largest one is before 1"), FEvacFollowRules::IsShotCounted(LargestKey, 1));
	TestFalse(TEXT("And 1 is after the largest one"), FEvacFollowRules::IsShotCounted(1, LargestKey));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacFollowNumbersTest, "Evac.Equipment.Follow.Numbers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacFollowNumbersTest::RunTest(const FString& Parameters)
{
	using namespace EvacFollowRulesTests;
	const TOptional<uint8> NotAwaited;
	// The owner has just reloaded the rifle and is ahead of the server. Meanwhile the server took rounds from the pistol and gave
	// spare ones for it.
	const int32 PistolType = static_cast<int32>(EEvacAmmoType::Pistol);
	FAgreed Case;
	Case.Own.Magazines[0] = 30;
	Case.Own.Spare[FAgreed::RifleType] = 60;
	Case.Rounds.Magazines[0] = 5;
	Case.Followed.Magazines[0] = 5;
	Case.Rounds.Spare[FAgreed::RifleType] = 85;
	Case.Followed.Spare[FAgreed::RifleType] = 85;
	Case.Rounds.Magazines[FAgreed::PistolPlace] = 7;
	Case.Rounds.Spare[PistolType] = 24;

	TestTrue(TEXT("The same weapons and hands: only what changed"), Case.Choose(NotAwaited) == EEvacFollow::Changed);
	const FEvacInventory Changed = Case.Follow(NotAwaited).Get(FEvacInventory());
	TestEqual(TEXT("Only changed: the reload ahead of the server stays"), Changed.Magazines[0], 30);
	TestEqual(TEXT("Only changed: the spare rounds of the reload stay"), Changed.Spare[FAgreed::RifleType], 60);
	TestEqual(TEXT("Only changed: the magazine the server changed is taken"), Changed.Magazines[FAgreed::PistolPlace], 7);
	TestEqual(TEXT("Only changed: the spare rounds the server changed are taken"), Changed.Spare[PistolType], 24);
	TestEqual(TEXT("Only changed: the hands stay"), Changed.Active, 0);

	// The server holstered the rifle. The hands differ, so all its numbers count.
	Case.Carried.Active = INDEX_NONE;
	Case.Carried.LastActive = 0;
	const FEvacInventory Everything = Case.Follow(NotAwaited).Get(FEvacInventory());
	TestEqual(TEXT("Everything: the server's magazine"), Everything.Magazines[0], 5);
	TestEqual(TEXT("Everything: the server's spare rounds"), Everything.Spare[FAgreed::RifleType], 85);
	TestEqual(TEXT("Everything: the server's pistol"), Everything.Magazines[FAgreed::PistolPlace], 7);
	TestEqual(TEXT("Everything: the server's hands"), Everything.Active, static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("Everything: the server's place last in hand"), Everything.LastActive, 0);

	Case.Carried.Weapons[0] = nullptr;
	TestNull(TEXT("The weapons are the server's"), Case.Follow(NotAwaited).Get(FEvacInventory()).GetWeapon(0));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
