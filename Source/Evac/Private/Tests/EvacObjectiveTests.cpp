#include "EvacGameplayTags.h"
#include "Misc/AutomationTest.h"
#include "Objectives/EvacObjectiveSet.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacObjectiveAdvanceTest, "Evac.Objectives.Advance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacObjectiveAdvanceTest::RunTest(const FString& Parameters)
{
	// The way out of the factory: find the car, get the gas can, fill the tank, take the wheel.
	const TArray<FGameplayTag> Steps = { UE::Evac::GameplayTags::Objective_VehicleFound, UE::Evac::GameplayTags::Objective_GasCanTaken,
		UE::Evac::GameplayTags::Objective_TankFilled, UE::Evac::GameplayTags::Objective_Driving };
	TSet<FGameplayTag> Happened;
	TestEqual(TEXT("Nothing yet: the first step"), UEvacObjectiveSet::Advance(Steps, Happened, 0), 0);

	Happened.Add(UE::Evac::GameplayTags::Objective_GasCanTaken);
	TestEqual(TEXT("The gas can found first: still the car"), UEvacObjectiveSet::Advance(Steps, Happened, 0), 0);

	Happened.Add(UE::Evac::GameplayTags::Objective_VehicleFound);
	TestEqual(TEXT("Then the car: past both, to the tank"), UEvacObjectiveSet::Advance(Steps, Happened, 0), 2);

	Happened.Add(UE::Evac::GameplayTags::Objective_TankFilled);
	Happened.Add(UE::Evac::GameplayTags::Objective_Driving);
	TestEqual(TEXT("All done: past the end"), UEvacObjectiveSet::Advance(Steps, Happened, 2), 4);

	TestEqual(TEXT("An event no step waits for changes nothing"),
		UEvacObjectiveSet::Advance(Steps, TSet<FGameplayTag>{ UE::Evac::GameplayTags::Objective_HelicopterCalled }, 0), 0);

	TestEqual(TEXT("An event taken back: to the step it completed"),
		UEvacObjectiveSet::GoBack(Steps, UE::Evac::GameplayTags::Objective_TankFilled, 4), 2);
	TestEqual(TEXT("Its step is still ahead: the list stays"),
		UEvacObjectiveSet::GoBack(Steps, UE::Evac::GameplayTags::Objective_TankFilled, 1), 1);
	TestEqual(TEXT("No step waits for it: the list stays"),
		UEvacObjectiveSet::GoBack(Steps, UE::Evac::GameplayTags::Objective_HelicopterCalled, 4), 4);

	// The trolley on the way out, left halfway: the pickup got past it and rammed the fence.
	FEvacObjectiveStep Trolley;
	Trolley.CompletedBy = UE::Evac::GameplayTags::Objective_ExitCleared;
	Trolley.AlsoCompletedBy.AddTag(UE::Evac::GameplayTags::Objective_FenceRammed);
	TestEqual(TEXT("Nothing yet: it waits for its own event"),
		UEvacObjectiveSet::GetStepEvent(Trolley, {}), FGameplayTag(UE::Evac::GameplayTags::Objective_ExitCleared));
	TestEqual(TEXT("The fence rammed: that will do"),
		UEvacObjectiveSet::GetStepEvent(Trolley, TSet<FGameplayTag>{ UE::Evac::GameplayTags::Objective_FenceRammed }),
			FGameplayTag(UE::Evac::GameplayTags::Objective_FenceRammed));
	TestEqual(TEXT("Its own event goes first"),
		UEvacObjectiveSet::GetStepEvent(Trolley, TSet<FGameplayTag>{ UE::Evac::GameplayTags::Objective_FenceRammed,
			UE::Evac::GameplayTags::Objective_ExitCleared }),
		FGameplayTag(UE::Evac::GameplayTags::Objective_ExitCleared));

	// A player who has a weapon is not told to get one because the other has none.
	TArray<FEvacObjectiveStep> Shelter;
	Shelter.AddDefaulted_GetRef().CompletedBy = UE::Evac::GameplayTags::Objective_PlayersArmed;
	Shelter.AddDefaulted_GetRef().CompletedBy = UE::Evac::GameplayTags::Objective_ShelterOpened;
	TestEqual(TEXT("Without a weapon: take one"), UEvacObjectiveSet::GetStepFor(Shelter, 0, false), 0);
	TestEqual(TEXT("Armed before the other: on to the door"), UEvacObjectiveSet::GetStepFor(Shelter, 0, true), 1);
	TestEqual(TEXT("Any other step is the same for both"), UEvacObjectiveSet::GetStepFor(Shelter, 1, true), 1);
	TestEqual(TEXT("All done stays all done"), UEvacObjectiveSet::GetStepFor(Shelter, 2, true), 2);
	return true;
}

namespace EvacObjectiveTests
{
	/** Walks the set as the game state does: after each event, past every step whose own or alternative event has happened. */
	int32 Walk(const UEvacObjectiveSet* Set, const TArray<FGameplayTag>& Events)
	{
		if (!IsValid(Set))
		{
			return INDEX_NONE;
		}
		TSet<FGameplayTag> Happened;
		int32 Index = 0;
		for (const FGameplayTag& Event : Events)
		{
			Happened.Add(Event);
			TArray<FGameplayTag> StepEvents;
			for (const FEvacObjectiveStep& Step : Set->Steps)
			{
				StepEvents.Add(UEvacObjectiveSet::GetStepEvent(Step, Happened));
			}
			Index = UEvacObjectiveSet::Advance(StepEvents, Happened, Index);
		}
		return Index;
	}

	/** Returns the first step that this event completes as its own. */
	int32 FindStep(const UEvacObjectiveSet* Set, const FGameplayTag& Event)
	{
		if (!IsValid(Set))
		{
			return INDEX_NONE;
		}
		return Set->Steps.IndexOfByPredicate([&Event](const FEvacObjectiveStep& Step)
		{
			return Step.CompletedBy == Event;
		});
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacObjectiveGarageOrderTest, "Evac.Objectives.GarageOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEvacObjectiveGarageOrderTest::RunTest(const FString& Parameters)
{
	// The map's actual list: the steps are in the right order, and none of them waits forever.
	const UEvacObjectiveSet* Set = LoadObject<UEvacObjectiveSet>(nullptr,
		TEXT("/Game/Evac/Objectives/DA_Objectives_Evac.DA_Objectives_Evac"));
	if (!TestNotNull(TEXT("DA_Objectives_Evac"), Set))
	{
		return false;
	}
	using namespace UE::Evac::GameplayTags;
	using EvacObjectiveTests::FindStep;
	using EvacObjectiveTests::Walk;
	const int32 Door = FindStep(Set, Objective_VehicleLocked);
	const int32 Keys = FindStep(Set, Objective_KeysTaken);
	const int32 Wheel = FindStep(Set, Objective_TankFoundEmpty);
	const int32 Fuel = FindStep(Set, Objective_GasCanTaken);
	const int32 Tank = FindStep(Set, Objective_TankFilled);
	const int32 Drive = FindStep(Set, Objective_Driving);
	const int32 Fence = FindStep(Set, Objective_FenceRammed);
	TestTrue(TEXT("Every step of the garage is there"),
		Door >= 0 && Keys >= 0 && Wheel >= 0 && Fuel >= 0 && Tank >= 0 && Drive >= 0 && Fence >= 0);
	TestTrue(TEXT("The door, the keys, the wheel, then the fuel and the drive"),
		Door < Keys && Keys < Wheel && Wheel < Fuel && Fuel < Tank && Tank < Drive && Drive < Fence);

	// The list starts with the weapons, but a door opened without them completes that step as well.
	const int32 Armed = FindStep(Set, Objective_PlayersArmed);
	const int32 Shelter = FindStep(Set, Objective_ShelterOpened);
	TestEqual(TEXT("First of all a weapon"), Armed, 0);
	TestEqual(TEXT("Everybody armed: out of the shelter"), Walk(Set, { Objective_PlayersArmed }), Shelter);
	TestEqual(TEXT("The door opened empty-handed: on to the car"), Walk(Set, { Objective_ShelterOpened }), Door);

	const FGameplayTag Start[] = { Objective_ShelterOpened, Objective_VehicleFound };
	const TArray<FGameplayTag> Events(Start, UE_ARRAY_COUNT(Start));
	TestEqual(TEXT("At the car nobody speaks of fuel: the next step is its door"), Walk(Set, Events), Door);

	// The events in Start followed by these, in the order they happen.
	const auto MakePath = [&Start](std::initializer_list<FGameplayTag> Rest) -> TArray<FGameplayTag>
	{
		TArray<FGameplayTag> All(Start, UE_ARRAY_COUNT(Start));
		All.Append(Rest);
		return All;
	};
	TestEqual(TEXT("In order: door, trolley, keys, wheel, can, tank, drive"),
		Walk(Set,
			MakePath({ Objective_VehicleLocked, Objective_ExitCleared, Objective_KeysTaken, Objective_TankFoundEmpty,
				Objective_GasCanTaken, Objective_TankFilled, Objective_Driving })), Fence);
	TestEqual(TEXT("The can found and poured first: the list still goes to the door"),
		Walk(Set, MakePath({ Objective_GasCanTaken, Objective_TankFilled })), Door);
	TestEqual(TEXT("... and on from there to the fence without an empty tank"),
		Walk(Set,
			MakePath({ Objective_GasCanTaken, Objective_TankFilled, Objective_VehicleLocked, Objective_ExitCleared, Objective_KeysTaken,
				Objective_Driving })), Fence);
	TestEqual(TEXT("The trolley pushed before the door"),
		Walk(Set,
			MakePath({ Objective_ExitCleared, Objective_VehicleLocked, Objective_KeysTaken, Objective_TankFoundEmpty,
				Objective_GasCanTaken, Objective_TankFilled, Objective_Driving })), Fence);
	TestEqual(TEXT("The keys taken before anyone tried the door"),
		Walk(Set,
			MakePath({ Objective_ExitCleared, Objective_KeysTaken, Objective_TankFoundEmpty, Objective_GasCanTaken, Objective_TankFilled,
				Objective_Driving })), Fence);
	TestEqual(TEXT("At the wheel of the empty car the list goes to the gas can"),
		Walk(Set, MakePath({ Objective_VehicleLocked, Objective_ExitCleared, Objective_KeysTaken, Objective_TankFoundEmpty })), Fuel);
	TestEqual(TEXT("A can taken earlier and left: from the wheel straight to the tank"),
		Walk(Set,
			MakePath({ Objective_GasCanTaken, Objective_VehicleLocked, Objective_ExitCleared, Objective_KeysTaken,
				Objective_TankFoundEmpty })), Tank);
	TestEqual(TEXT("The trolley left half way and the fence rammed"),
		Walk(Set,
			MakePath({ Objective_VehicleLocked, Objective_KeysTaken, Objective_TankFoundEmpty, Objective_GasCanTaken,
				Objective_TankFilled, Objective_Driving, Objective_FenceRammed })), Fence + 1);

	TArray<FGameplayTag> StepEvents;
	for (const FEvacObjectiveStep& Step : Set->Steps)
	{
		StepEvents.Add(Step.CompletedBy);
	}
	TestEqual(TEXT("The hold is lost: back to the radio, the last step"),
		UEvacObjectiveSet::GoBack(StepEvents, Objective_HelicopterCalled, StepEvents.Num()), StepEvents.Num() - 1);
	return true;
}

#endif
