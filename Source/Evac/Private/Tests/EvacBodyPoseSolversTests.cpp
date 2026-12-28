#include "Animation/EvacAnimInputs.h"
#include "Animation/EvacBodyAnimTuning.h"
#include "Animation/EvacLocomotionSolver.h"
#include "Animation/EvacOverlaySolver.h"
#include "Animation/EvacUpperBodySolver.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace EvacBodyPoseSolversTests
{
	constexpr float Frame = 1.f / 60.f;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacRestPoseBlendTest, "Evac.Animation.Overlay.RestPose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacRestPoseBlendTest::RunTest(const FString& Parameters)
{
	using namespace EvacBodyPoseSolversTests;

	const FEvacBodyAnimTuning Tuning;
	FEvacOverlaySolver Solver;
	FEvacAnimInputs Inputs;
	Inputs.bValid = true;
	Inputs.bDown = true;
	Inputs.bShowRestPose = true;
	Solver.ShowRestPose();
	Solver.Update(Inputs, Tuning, Frame);
	TestEqual(TEXT("a body at rest keeps its pose"), Solver.GetPose().RestPoseAlpha, 1.f);
	TestEqual(TEXT("and its feet are not put on the ground"), Solver.GetPose().FootPlacementAlpha, 0.f);

	Inputs.bShowRestPose = false;
	Inputs.bDown = false;
	Inputs.bGettingUp = true;
	Solver.Update(Inputs, Tuning, Frame);
	const float Rising = Solver.GetPose().RestPoseAlpha;
	TestTrue(TEXT("the pose fades while the character gets up"), Rising > 0.f && Rising < 1.f);
	constexpr int32 TwoSeconds = 120;
	for (int32 Index = 0; Index < TwoSeconds; ++Index)
	{
		Solver.Update(Inputs, Tuning, Frame);
	}
	TestEqual(TEXT("and is gone completely"), Solver.GetPose().RestPoseAlpha, 0.f);

	Solver.ShowRestPose();
	Inputs.bGettingUp = false;
	Solver.Update(Inputs, Tuning, Frame);
	TestEqual(TEXT("put back on the feet, it goes at once"), Solver.GetPose().RestPoseAlpha, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacUpperBodyAimTest, "Evac.Animation.UpperBody.Aim",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacUpperBodyAimTest::RunTest(const FString& Parameters)
{
	using namespace EvacBodyPoseSolversTests;

	const FEvacBodyAnimTuning Tuning;
	const FEvacLocomotionSolver Locomotion;
	FEvacUpperBodySolver Solver;
	FEvacAnimInputs Inputs;
	Inputs.bValid = true;
	Inputs.AimShare = 1.f;
	Inputs.AimRotation = FRotator(20.f, 30.f, 0.f);
	const FEvacUpperBodySet Set;
	const auto Step = [&Solver, &Inputs, &Tuning, &Set, &Locomotion]()
	{
		Solver.Update(Inputs, Tuning, Set, Locomotion, /*bMotionMatching=*/ false, Frame);
	};

	Step();
	TestEqual(TEXT("looks where the camera looks: pitch"), Solver.GetPose().AimPitch, 20.f);
	TestEqual(TEXT("looks where the camera looks: yaw"), Solver.GetPose().AimYaw, 30.f);

	Inputs.bDown = true;
	Step();
	TestEqual(TEXT("a body on the ground does not follow"), Solver.GetPose().AimYaw, 0.f);

	Inputs.bDown = false;
	Step();
	TestTrue(TEXT("up again it follows little by little"), Solver.GetPose().AimYaw > 0.f && Solver.GetPose().AimYaw < 30.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacUpperBodyHandTest, "Evac.Animation.UpperBody.LeftHand",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacUpperBodyHandTest::RunTest(const FString& Parameters)
{
	using namespace EvacBodyPoseSolversTests;

	const FEvacBodyAnimTuning Tuning;
	const FEvacLocomotionSolver Locomotion;
	FEvacUpperBodySolver Solver;
	FEvacAnimInputs Inputs;
	FEvacUpperBodySet Set;
	Solver.Update(Inputs, Tuning, Set, Locomotion, /*bMotionMatching=*/ false, Frame);
	TestEqual(TEXT("nothing to hold"), Solver.GetPose().LeftHandGripAlpha, 0.f);

	Inputs.bLeftHandGrip = true;
	Solver.Update(Inputs, Tuning, Set, Locomotion, /*bMotionMatching=*/ false, Frame);
	const float Reaching = Solver.GetPose().LeftHandGripAlpha;
	TestTrue(TEXT("after a reload the hand comes back gradually"), Reaching > 0.f && Reaching < 1.f);

	Set.bJustDrawn = true;
	Solver.Update(Inputs, Tuning, Set, Locomotion, /*bMotionMatching=*/ false, Frame);
	TestEqual(TEXT("on a weapon just taken it is at once"), Solver.GetPose().LeftHandGripAlpha, 1.f);

	Set.bJustDrawn = false;
	Set.bJustLinked = true;
	Inputs.bLeftHandGrip = false;
	Solver.Update(Inputs, Tuning, Set, Locomotion, /*bMotionMatching=*/ false, Frame);
	const float Leaving = Solver.GetPose().LeftHandGripAlpha;
	TestTrue(TEXT("a weapon put away is let go of gradually"), Leaving > 0.f && Leaving < 1.f);

	Inputs.bLeftHandGrip = true;
	Inputs.bCarryingGasCan = true;
	Solver.Update(Inputs, Tuning, Set, Locomotion, /*bMotionMatching=*/ false, Frame);
	TestTrue(TEXT("a gas can takes it off"), Solver.GetPose().LeftHandGripAlpha < Leaving);
	return true;
}

#endif
