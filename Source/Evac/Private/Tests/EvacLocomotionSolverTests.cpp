#include "Animation/EvacAnimInputs.h"
#include "Animation/EvacBodyAnimTuning.h"
#include "Animation/EvacLocomotionSolver.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace EvacLocomotionSolverTests
{
	constexpr float Frame = 1.f / 60.f;
	constexpr float RunSpeed = 400.f;
	constexpr float FullInput = 1000.f;

	/** On the ground, facing +X, with the stick pushed forward by this fraction and the speed already reached. */
	FEvacAnimInputs MakeInputs(const float Speed, const float Stick)
	{
		FEvacAnimInputs Inputs;
		Inputs.bValid = true;
		Inputs.bIsMovingOnGround = true;
		Inputs.MaxAcceleration = FullInput;
		Inputs.RunSpeed = RunSpeed;
		Inputs.Velocity = FVector(Speed, 0.f, 0.f);
		Inputs.Acceleration = FVector(FullInput * Stick, 0.f, 0.f);
		return Inputs;
	}

	/** One frame in which the character covers exactly the distance its velocity implies. */
	void Step(FEvacLocomotionSolver& Solver, FEvacAnimInputs& Inputs)
	{
		Inputs.Location += Inputs.Velocity * Frame;
		Solver.Update(Inputs, FEvacBodyAnimTuning(), Frame);
		Solver.UpdateRootYawOffset(FEvacBodyAnimTuning(), Frame);
	}

	EEvacGait GetGaitAt(FEvacLocomotionSolver& Solver, FEvacAnimInputs Inputs)
	{
		// The first of the two frames measures no distance.
		Step(Solver, Inputs);
		Step(Solver, Inputs);
		return Solver.GetGait();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacLocomotionGaitTest, "Evac.Animation.Locomotion.Gait",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacLocomotionGaitTest::RunTest(const FString& Parameters)
{
	using namespace EvacLocomotionSolverTests;

	FEvacLocomotionSolver Solver;
	TestTrue(TEXT("a full stick runs"), GetGaitAt(Solver, MakeInputs(RunSpeed, 1.f)) == EEvacGait::Run);
	TestTrue(TEXT("a stick pushed a little walks"), GetGaitAt(Solver, MakeInputs(150.f, 0.3f)) == EEvacGait::Walk);
	TestTrue(TEXT("a stop keeps the walk"), GetGaitAt(Solver, MakeInputs(100.f, 0.f)) == EEvacGait::Walk);
	TestTrue(TEXT("well above the run speed it is a sprint"), GetGaitAt(Solver, MakeInputs(RunSpeed + 150.f, 1.f)) == EEvacGait::Sprint);

	FEvacAnimInputs Crouched = MakeInputs(150.f, 1.f);
	Crouched.bCrouched = true;
	TestTrue(TEXT("a crouch"), GetGaitAt(Solver, Crouched) == EEvacGait::Crouch);
	TestTrue(TEXT("up again without input it walks"), GetGaitAt(Solver, MakeInputs(0.f, 0.f)) == EEvacGait::Walk);
	Crouched.bDown = true;
	TestTrue(TEXT("who lies does not crouch"), GetGaitAt(Solver, Crouched) != EEvacGait::Crouch);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacLocomotionWalkZoneTest, "Evac.Animation.Locomotion.WalkZone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacLocomotionWalkZoneTest::RunTest(const FString& Parameters)
{
	using namespace EvacLocomotionSolverTests;

	// Between the two fractions of the run speed that separate the walk from the run.
	constexpr float BetweenSpeed = RunSpeed * 0.66f;
	FEvacLocomotionSolver Solver;
	FEvacAnimInputs Inputs = MakeInputs(150.f, 0.f);
	Inputs.bInWalkZone = true;
	TestTrue(TEXT("slow is a walk"), GetGaitAt(Solver, Inputs) == EEvacGait::Walk);
	Inputs.Velocity.X = BetweenSpeed;
	TestTrue(TEXT("a walk stays a walk a little faster"), GetGaitAt(Solver, Inputs) == EEvacGait::Walk);
	Inputs.Velocity.X = RunSpeed;
	TestTrue(TEXT("fast is a run"), GetGaitAt(Solver, Inputs) == EEvacGait::Run);
	Inputs.Velocity.X = BetweenSpeed;
	TestTrue(TEXT("a run stays a run a little slower"), GetGaitAt(Solver, Inputs) == EEvacGait::Run);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacLocomotionBlockedTest, "Evac.Animation.Locomotion.Blocked",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacLocomotionBlockedTest::RunTest(const FString& Parameters)
{
	using namespace EvacLocomotionSolverTests;

	FEvacLocomotionSolver Solver;
	FEvacAnimInputs Inputs = MakeInputs(RunSpeed, 1.f);
	Step(Solver, Inputs);
	Step(Solver, Inputs);
	TestTrue(TEXT("runs"), Solver.HasVelocity() && !Solver.IsBlocked());

	// Path following keeps the velocity in front of a closed door, but no distance is covered.
	constexpr int32 HalfSecond = 30;
	for (int32 Index = 0; Index < HalfSecond; ++Index)
	{
		Solver.Update(Inputs, FEvacBodyAnimTuning(), Frame);
	}
	TestTrue(TEXT("stands before a wall"), Solver.IsBlocked() && !Solver.HasVelocity() && !Solver.HasAcceleration());

	Step(Solver, Inputs);
	TestTrue(TEXT("free again"), Solver.HasVelocity() && !Solver.IsBlocked());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacLocomotionRootYawTest, "Evac.Animation.Locomotion.RootYawOffset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacLocomotionRootYawTest::RunTest(const FString& Parameters)
{
	using namespace EvacLocomotionSolverTests;

	const FEvacBodyAnimTuning Tuning;
	FEvacLocomotionSolver Solver;
	FEvacAnimInputs Inputs = MakeInputs(0.f, 0.f);
	Step(Solver, Inputs);

	constexpr float Turn = 60.f;
	Inputs.Rotation.Yaw += Turn;
	Solver.RequestRootYawOffsetMode(EEvacRootYawOffsetMode::Accumulate);
	Step(Solver, Inputs);
	TestEqual(TEXT("the feet stay where they were"), Solver.GetRootYawOffset(), -Turn);
	TestTrue(TEXT("and are due to turn"), Solver.ShouldTurnInPlace(Tuning));

	Solver.RequestRootYawOffsetMode(EEvacRootYawOffsetMode::Hold);
	Inputs.Rotation.Yaw += Turn;
	Step(Solver, Inputs);
	TestEqual(TEXT("held"), Solver.GetRootYawOffset(), -Turn);

	Solver.RequestRootYawOffsetMode(EEvacRootYawOffsetMode::Accumulate);
	Inputs.Rotation.Yaw += 1.5f * Turn;
	Step(Solver, Inputs);
	TestEqual(TEXT("no further than the limit"), Solver.GetRootYawOffset(), -Tuning.RootYawOffsetLimit);

	// The animation has 90 degrees left, then 30, so it has turned by 60, at half weight.
	Solver.BeginTurnInPlace();
	Solver.ApplyTurnYawCurve(/*Weight=*/ 0.5f, /*WeightedTurnYaw=*/ 45.f);
	TestFalse(TEXT("the turn has begun"), Solver.IsTurnCurveFinished());
	Solver.ApplyTurnYawCurve(/*Weight=*/ 0.5f, /*WeightedTurnYaw=*/ 15.f);
	TestEqual(TEXT("the feet have turned with the animation"), Solver.GetRootYawOffset(), -Tuning.RootYawOffsetLimit + 60.f);
	Solver.ApplyTurnYawCurve(/*Weight=*/ 0.f, /*WeightedTurnYaw=*/ 0.f);
	TestTrue(TEXT("the turn is over"), Solver.IsTurnCurveFinished());

	const float Before = FMath::Abs(Solver.GetRootYawOffset());
	Step(Solver, Inputs);
	TestTrue(TEXT("without a request it blends out"), FMath::Abs(Solver.GetRootYawOffset()) < Before);
	return true;
}

#endif
