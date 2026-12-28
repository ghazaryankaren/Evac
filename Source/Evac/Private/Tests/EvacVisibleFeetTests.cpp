#include "Animation/EvacVisibleAnimInstance.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacVisibleFeetTest, "Evac.Animation.VisibleFeet",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacVisibleFeetTest::RunTest(const FString& Parameters)
{
	// The body's foot and Sarah's in their reference poses, both soles flat (values from the meshes). The bone axes differ.
	const FQuat BodyAxes = FRotator(-60.f, 90.f, 0.f).Quaternion();
	const FQuat OwnAxes = FRotator(20.f, -35.f, 110.f).Quaternion();
	const FTransform BodyFoot(BodyAxes, FVector(12.0, 0.0, 8.24));
	const FTransform BodyToes(BodyAxes, FVector(12.0, 15.0, 0.75));
	const FTransform OwnFoot(OwnAxes, FVector(10.0, 1.0, 7.97));
	const FTransform OwnToes(OwnAxes, FVector(10.0, 13.7, 0.97));
	constexpr float Lift = 2.4f;

	const FEvacVisibleFoot Flat = UEvacVisibleAnimInstance::GetFootFor({ BodyFoot, BodyToes }, { BodyFoot, BodyToes },
		{ OwnFoot, OwnToes }, Lift);
	TestTrue(TEXT("The body stands flat: the boot lies as in its own reference pose"),
		Flat.Foot.Quaternion().Equals(OwnAxes, 1.e-3f) && Flat.Toes.Quaternion().Equals(OwnAxes, 1.e-3f));
	TestEqual(TEXT("... its toe joint a thicker sole over the body's"),
		Flat.Ankle.Z - (OwnFoot.GetLocation().Z - OwnToes.GetLocation().Z), 0.75 + Lift, 1.e-3);

	// The back foot of a crouch: the heel raised by 35 degrees around the toe joint, the toes on the floor.
	const FQuat HeelUp(FVector::ForwardVector, FMath::DegreesToRadians(-35.0));
	const FTransform Raised(HeelUp * BodyAxes,
		BodyToes.GetLocation() + HeelUp.RotateVector(BodyFoot.GetLocation() - BodyToes.GetLocation()));
	const FEvacVisibleFoot Back = UEvacVisibleAnimInstance::GetFootFor({ Raised, BodyToes }, { BodyFoot, BodyToes },
		{ OwnFoot, OwnToes }, Lift);
	TestTrue(TEXT("The heel goes up"), Back.Ankle.Z > Flat.Ankle.Z + 2.0);
	TestTrue(TEXT("... the toes stay flat"), Back.Toes.Quaternion().Equals(OwnAxes, 1.e-3f));
	const FVector ToeJoint = Back.Ankle + HeelUp.RotateVector(OwnToes.GetLocation() - OwnFoot.GetLocation());
	TestEqual(TEXT("... and the toe joint is no lower than with the foot flat"), ToeJoint.Z, 0.75 + Lift, 1.e-3);

	// Hip-to-ankle distance divided by leg length, measured on the body: 0.47 running, 0.34 in the deepest crouch, 0.10 getting
	// up.
	TestEqual(TEXT("A straight leg goes all the way"), UEvacVisibleAnimInstance::GetFeetWeightFor(1.f), 1.f);
	TestEqual(TEXT("... so does the deepest crouch"), UEvacVisibleAnimInstance::GetFeetWeightFor(0.34f), 1.f);
	TestEqual(TEXT("... a leg folded against itself is left to the retarget"), UEvacVisibleAnimInstance::GetFeetWeightFor(0.10f), 0.f);
	const float Between = UEvacVisibleAnimInstance::GetFeetWeightFor(0.25f);
	TestTrue(TEXT("... with no jump between the two"), Between > 0.2f && Between < 0.8f);
	return true;
}

#endif
