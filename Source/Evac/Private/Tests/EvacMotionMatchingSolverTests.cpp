#include "Animation/EvacAnimInputs.h"
#include "Animation/EvacBodyAnimTuning.h"
#include "Animation/EvacLocomotionSolver.h"
#include "Animation/EvacMotionMatchingSolver.h"
#include "Misc/AutomationTest.h"
#include "PoseSearch/PoseSearchDatabase.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace EvacMotionMatchingSolverTests
{
	constexpr float Frame = 1.f / 60.f;
	constexpr float WalkSpeed = 200.f;

	/** The two solvers for a character that walks forward or stands on the ground. */
	struct FWalker
	{
		FEvacAnimInputs Inputs;
		FEvacLocomotionSolver Locomotion;
		FEvacMotionMatchingSolver Motion;

		FWalker()
		{
			Inputs.bValid = true;
			Inputs.bIsMovingOnGround = true;
			Inputs.MaxAcceleration = 1000.f;
			Inputs.RunSpeed = 400.f;
			Inputs.IntendedSpeed = WalkSpeed;
			Walk(/*bInWalks=*/ false);
		}

		void Walk(const bool bInWalks)
		{
			Inputs.Velocity = FVector(bInWalks ? WalkSpeed : 0.f, 0.f, 0.f);
			Inputs.Acceleration = FVector(bInWalks ? Inputs.MaxAcceleration : 0.f, 0.f, 0.f);
		}

		void Run(const float Seconds)
		{
			const FEvacBodyAnimTuning Tuning;
			for (float Time = 0.f; Time < Seconds; Time += Frame)
			{
				Inputs.Location += Inputs.Velocity * Frame;
				Locomotion.Update(Inputs, Tuning, Frame);
				Motion.Update(Inputs, Tuning, Locomotion, Frame);
			}
		}
	};

	FEvacMotionSet MakeSet()
	{
		FEvacMotionSet Set;
		Set.Walk.Database = NewObject<UPoseSearchDatabase>();
		Set.Walk.Speed = 2.f * WalkSpeed;
		return Set;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacMotionMatchingChoiceTest, "Evac.Animation.MotionMatching.Choice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacMotionMatchingChoiceTest::RunTest(const FString& Parameters)
{
	using namespace EvacMotionMatchingSolverTests;

	const FEvacBodyAnimTuning Tuning;
	FWalker Walker;
	Walker.Walk(/*bInWalks=*/ true);
	Walker.Run(1.f);
	TestFalse(TEXT("without clips it never takes over"), Walker.Motion.IsActive());

	Walker.Motion.SetClips(MakeSet());
	Walker.Walk(/*bInWalks=*/ false);
	Walker.Run(1.f);
	TestFalse(TEXT("standing stays with the state machine"), Walker.Motion.IsActive());
	Walker.Walk(/*bInWalks=*/ true);
	Walker.Run(Frame);
	TestTrue(TEXT("the first push of the stick starts it"), Walker.Motion.IsActive());
	TestEqual(TEXT("clips twice as fast stretch the way"), Walker.Motion.GetStretch(), 2.f);
	TestTrue(TEXT("and play slower"), Walker.Motion.GetPlayRate() < 1.f);

	Walker.Walk(/*bInWalks=*/ false);
	Walker.Run(0.5f * Tuning.MotionSettleTime);
	TestTrue(TEXT("a stop settles, the feet held"), Walker.Motion.IsActive() && Walker.Motion.HoldsFeet());
	Walker.Run(Tuning.MotionSettleTime);
	TestFalse(TEXT("then the idle takes over"), Walker.Motion.IsActive() || Walker.Motion.HoldsFeet());

	Walker.Walk(/*bInWalks=*/ true);
	Walker.Inputs.SeatPose = 1;
	Walker.Run(1.f);
	TestFalse(TEXT("not in a seat"), Walker.Motion.IsActive());
	Walker.Inputs.SeatPose = 0;

	Walker.Inputs.bIsMovingOnGround = false;
	Walker.Run(Frame);
	Walker.Inputs.bIsMovingOnGround = true;
	Walker.Run(0.5f * Tuning.MotionAfterLandingTime);
	TestFalse(TEXT("the landing plays first"), Walker.Motion.IsActive());
	Walker.Run(Tuning.MotionAfterLandingTime);
	TestTrue(TEXT("and goes over into the walk"), Walker.Motion.IsActive());
	return true;
}

#endif
