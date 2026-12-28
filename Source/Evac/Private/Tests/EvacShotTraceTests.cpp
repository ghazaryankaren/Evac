#include "Combat/EvacGrenadeDefinition.h"
#include "Combat/EvacHealthRegenEffect.h"
#include "Combat/EvacHitPhysicsComponent.h"
#include "Combat/EvacShotTrace.h"
#include "Combat/EvacSpreadState.h"
#include "Combat/EvacThrowPreviewComponent.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "Misc/AutomationTest.h"
#include "Tests/EvacTestWorld.h"
#include "World/EvacCheckpoint.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacShotTraceTest, "Evac.Combat.Shooting.ShotTrace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEvacShotTraceTest::RunTest(const FString& Parameters)
{
	const FEvacTestWorld Test;
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	const FCollisionQueryParams Params;
	const FVector Start(0.f, 0.f, 0.f);
	const FVector End(3000.f, 0.f, 0.f);
	FHitResult Hit;

	// A checkpoint's box does not stop a shot at an enemy who stands in it.
	AEvacCheckpoint* Checkpoint = Test.World->SpawnActor<AEvacCheckpoint>(FVector(1000.f, 0.f, 0.f), FRotator::ZeroRotator);
	TestTrue(TEXT("The plain query does meet the checkpoint"),
		Test.World->LineTraceSingleByObjectType(Hit, Start, End, Objects, Params) && Hit.GetActor() == Checkpoint);
	TestFalse(TEXT("A shot flies through a checkpoint"), FEvacShotTrace::FindStop(Test.World, Hit, Start, End, Objects, Params));
	TestFalse(TEXT("And out of one"), FEvacShotTrace::FindStop(Test.World, Hit, FVector(1000.f, 0.f, 0.f), End, Objects, Params));

	UBoxComponent* Wall = Test.AddBox(FVector(2000.f, 0.f, 0.f), TEXT("BlockAll"));
	TestTrue(TEXT("A wall behind the checkpoint stops it"),
		FEvacShotTrace::FindStop(Test.World, Hit, Start, End, Objects, Params) && Hit.GetComponent() == Wall);

	// A wall that blocks only characters (at the checkpoint gate) is invisible, so it does not stop a shot.
	UBoxComponent* PeopleOnly = Test.AddBox(FVector(500.f, 0.f, 0.f), TEXT("BlockAll"));
	PeopleOnly->SetCollisionResponseToAllChannels(ECR_Ignore);
	PeopleOnly->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	TestTrue(TEXT("An unseen wall lets the shot on to the real one"),
		FEvacShotTrace::FindStop(Test.World, Hit, Start, End, Objects, Params) && Hit.GetComponent() == Wall);

	// What gives cover from a melee attack and from a blast.
	const FVector Near(1500.f, 0.f, 0.f);
	TestFalse(TEXT("Neither the checkpoint nor the unseen wall gives cover"), FEvacShotTrace::IsCovered(Test.World, Start, Near, Params));
	TestTrue(TEXT("A wall does"), FEvacShotTrace::IsCovered(Test.World, Start, End, Params));
	UBoxComponent* Door = Test.AddBox(FVector(1200.f, 0.f, 0.f), TEXT("BlockAllDynamic"));
	TestTrue(TEXT("So does a door"), FEvacShotTrace::IsCovered(Test.World, Start, Near, Params));
	Door->SetCollisionProfileName(TEXT("PhysicsActor"));
	TestFalse(TEXT("A loose thing does not"), FEvacShotTrace::IsCovered(Test.World, Start, Near, Params));
	Door->SetCollisionProfileName(TEXT("IgnoreOnlyPawn"));
	TestFalse(TEXT("Nor does what lies on the floor to be picked up"), FEvacShotTrace::IsCovered(Test.World, Start, Near, Params));
	TestTrue(TEXT("But a wall behind it does"), FEvacShotTrace::IsCovered(Test.World, Start, End, Params));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacThrowStartTest, "Evac.Combat.Grenade.ThrowStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEvacThrowStartTest::RunTest(const FString& Parameters)
{
	const FEvacTestWorld Test;
	const UEvacGrenadeDefinition* Grenade = NewObject<UEvacGrenadeDefinition>();
	const AActor* Thrower = Test.AddBox(FVector::ZeroVector, TEXT("NoCollision"))->GetOwner();
	TestEqual(TEXT("In the open the grenade leaves the hand"),
		FEvacThrowPath::GetStart(Thrower, Grenade, FRotator::ZeroRotator), Grenade->ReleaseOffset);

	// The near side of the door is within the hand's reach. The box is 100 cm deep.
	constexpr double DoorDistance = 45.0;
	Test.AddBox(FVector(DoorDistance + 50.0, 0.0, 0.0), TEXT("BlockAllDynamic"));
	const FVector Start = FEvacThrowPath::GetStart(Thrower, Grenade, FRotator::ZeroRotator);
	TestTrue(TEXT("At a closed door it stays on the thrower's side"), Start.X + UEvacGrenadeDefinition::CollisionRadius < DoorDistance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacSpreadTest, "Evac.Combat.Shooting.Spread",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacSpreadTest::RunTest(const FString& Parameters)
{
	UEvacWeaponDefinition* Rifle = NewObject<UEvacWeaponDefinition>();
	Rifle->HipSpread = 2.5f;
	Rifle->AimSpread = 0.5f;
	Rifle->MoveSpread = 2.f;
	Rifle->AimMoveSpread = 0.5f;
	Rifle->SpreadPerShot = 0.5f;
	Rifle->SpreadRecovery = 5.f;
	Rifle->MaxSpread = 6.f;
	// Runs the spread in that stance for that long, frame by frame.
	const auto Run = [Rifle](FEvacSpreadState& State, bool bAiming, float Move, float Seconds) -> void
	{
		for (float Time = 0.f; Time < Seconds; Time += 0.02f)
		{
			State.Tick(Rifle, { .bAiming = bAiming, .MoveShare = Move }, 0.02f);
		}
	};
	FEvacSpreadState State;
	State.Tick(Rifle, FEvacSpreadState::FStance(), 0.02f);
	TestEqual(TEXT("Standing: the hip's cone at once"), State.GetAngle(Rifle), 2.5f, 0.01f);
	Run(State, false, 1.f, 1.f);
	TestEqual(TEXT("On the run: wider"), State.GetAngle(Rifle), 4.5f, 0.05f);
	Run(State, true, 0.f, 1.f);
	TestEqual(TEXT("Aimed and still: tight"), State.GetAngle(Rifle), 0.5f, 0.05f);
	State.AddShot(Rifle);
	State.AddShot(Rifle);
	TestEqual(TEXT("Two shots widen it"), State.GetAngle(Rifle), 1.5f, 0.05f);
	Run(State, true, 0.f, 0.5f);
	TestEqual(TEXT("And it comes back"), State.GetAngle(Rifle), 0.5f, 0.05f);
	Run(State, false, 1.f, 1.f);
	for (int32 Shot = 0; Shot < 40; ++Shot)
	{
		State.AddShot(Rifle);
	}
	TestEqual(TEXT("A long burst on the run: never over the limit"), State.GetAngle(Rifle), 6.f, 0.01f);
	State.Tick(nullptr, FEvacSpreadState::FStance(), 0.02f);
	State.Tick(Rifle, FEvacSpreadState::FStance(), 0.02f);
	TestEqual(TEXT("Put away and drawn again: the hip's cone at once"), State.GetAngle(Rifle), 2.5f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacHitPhysicsWeightTest, "Evac.Combat.HitPhysics.Weight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacHitPhysicsWeightTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Full at the hit"), UEvacHitPhysicsComponent::GetWeightAt(0.f, 0.15f, 0.35f), 1.f);
	TestEqual(TEXT("Full through the hold"), UEvacHitPhysicsComponent::GetWeightAt(0.15f, 0.15f, 0.35f), 1.f);
	TestEqual(TEXT("Half way out"), UEvacHitPhysicsComponent::GetWeightAt(0.325f, 0.15f, 0.35f), 0.5f, 0.01f);
	TestEqual(TEXT("Gone at the end"), UEvacHitPhysicsComponent::GetWeightAt(0.5f, 0.15f, 0.35f), 0.f, 0.001f);
	TestEqual(TEXT("And after it"), UEvacHitPhysicsComponent::GetWeightAt(3.f, 0.15f, 0.35f), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacHealthRegenTest, "Evac.Combat.HealthRegen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacHealthRegenTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("One percent of a hundred"), UEvacHealthRegenEffect::GetAmountPerSecond(100.f, 1.f), 1.f);
	TestEqual(TEXT("Two percent of 250"), UEvacHealthRegenEffect::GetAmountPerSecond(250.f, 2.f), 5.f);
	TestEqual(TEXT("Off"), UEvacHealthRegenEffect::GetAmountPerSecond(100.f, 0.f), 0.f);
	return true;
}

#endif
