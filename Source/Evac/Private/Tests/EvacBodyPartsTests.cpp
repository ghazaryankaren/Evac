#include "Combat/EvacBodyParts.h"
#include "Combat/EvacThrowPreviewComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacBodyPartsTest, "Evac.Combat.BodyParts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacBodyPartsTest::RunTest(const FString& Parameters)
{
	const FEvacBodyPartDamage Damage;
	TestEqual(TEXT("The head takes twice"), Damage.Get(EEvacBodyPart::Head), 2.f);
	TestEqual(TEXT("The torso as it is"), Damage.Get(EEvacBodyPart::Torso), 1.f);
	TestEqual(TEXT("An arm three quarters"), Damage.Get(EEvacBodyPart::Arm), 0.75f);
	TestEqual(TEXT("A leg three quarters"), Damage.Get(EEvacBodyPart::Leg), 0.75f);

	// Someone standing 5 m away with the right arm held out in front of the chest.
	using FPiece = FEvacBodyParts::FPiece;
	const FPiece Body[] = {
		{ FVector(500, 0, 95), FVector(500, 0, 145), 18.f, EEvacBodyPart::Torso },
		{ FVector(500, 0, 160), FVector(500, 0, 170), 13.f, EEvacBodyPart::Head },
		{ FVector(500, 20, 140), FVector(460, 0, 125), 7.f, EEvacBodyPart::Arm },
		{ FVector(500, 10, 90), FVector(500, 12, 10), 9.f, EEvacBodyPart::Leg },
	};
	const auto ChooseAt = [&Body](double Y, double Z)
	{
		return FEvacBodyParts::Choose(Body, FVector(0, Y, Z), FVector::ForwardVector);
	};
	TestEqual(TEXT("At the face"), ChooseAt(0, 165), EEvacBodyPart::Head);
	TestEqual(TEXT("At the belly"), ChooseAt(0, 100), EEvacBodyPart::Torso);
	TestEqual(TEXT("At the arm before the chest: the arm stops it"), ChooseAt(0, 125), EEvacBodyPart::Arm);
	TestEqual(TEXT("At the shin"), ChooseAt(12, 30), EEvacBodyPart::Leg);
	TestEqual(TEXT("Past the ear, still on the capsule: the nearest but the head"), ChooseAt(25, 168), EEvacBodyPart::Torso);
	TestEqual(TEXT("Nothing known: the torso"),
		FEvacBodyParts::Choose({}, FVector::ZeroVector, FVector::ForwardVector), EEvacBodyPart::Torso);
	for (const EEvacBodyPart Part : { EEvacBodyPart::Torso, EEvacBodyPart::Head, EEvacBodyPart::Arm, EEvacBodyPart::Leg })
	{
		TestEqual(TEXT("The part survives the report"), FEvacBodyParts::GetPart(FEvacBodyParts::GetBone(Part)), Part);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacThrowPathTest, "Evac.Combat.ThrowPath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacThrowPathTest::RunTest(const FString& Parameters)
{
	const FVector After = FEvacThrowPath::Bounce(FVector(1000, 0, -500), FVector::UpVector, 0.35f, 0.6f);
	TestEqual(TEXT("Friction takes off the way along the ground"), After.X, 400.0, 0.01);
	TestEqual(TEXT("It comes up slower than it fell"), After.Z, 175.0, 0.01);
	TestEqual(TEXT("Going away already, nothing changes"),
		FEvacThrowPath::Bounce(FVector(0, 0, 100), FVector::UpVector, 0.35f, 0.6f), FVector(0, 0, 100));

	const FVector Path[] = { FVector(0, 0, 0), FVector(100, 0, 0), FVector(100, 50, 0) };
	TestEqual(TEXT("The whole length"), FEvacThrowPath::GetLength(Path), 150.0, 0.01);
	FVector Point;
	FVector Way;
	TestTrue(TEXT("A point on the second piece"), FEvacThrowPath::TryGetPointAt(Path, 120.0, Point, Way));
	TestEqual(TEXT("its place"), Point, FVector(100, 20, 0));
	TestEqual(TEXT("its way"), Way, FVector(0, 1, 0));
	TestFalse(TEXT("Past the end there is none"), FEvacThrowPath::TryGetPointAt(Path, 151.0, Point, Way));
	return true;
}

#endif
