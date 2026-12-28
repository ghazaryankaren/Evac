#include "Misc/AutomationTest.h"
#include "Net/EvacPackedAcceleration.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace EvacPackedAccelerationTests
{
	constexpr float MaxAcceleration = 2048.f;

	/** Returns the worst horizontal error: half a heading step at full strength plus half a strength step. */
	float MaxHorizontalError()
	{
		const float HalfHeadingStep = UE_PI / 256.f;
		const float HalfStrengthStep = 0.5f / 255.f * MaxAcceleration;
		return MaxAcceleration * HalfHeadingStep + HalfStrengthStep + 1.f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacPackedAccelerationRoundTripTest, "Evac.Net.PackedAcceleration.RoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacPackedAccelerationRoundTripTest::RunTest(const FString& Parameters)
{
	using namespace EvacPackedAccelerationTests;

	const TArray<FVector> Samples = {
		FVector(MaxAcceleration, 0.f, 0.f),
		FVector(0.f, MaxAcceleration, 0.f),
		FVector(-MaxAcceleration, 0.f, 0.f),
		FVector(0.f, -MaxAcceleration, 0.f),
		FVector(700.f, -1300.f, 0.f),
		FVector(-1448.f, -1448.f, 0.f),
		FVector(300.f, 200.f, -900.f),
		FVector(10.f, 5.f, 0.f),
	};

	for (const FVector& Sample : Samples)
	{
		const FVector Unpacked = FEvacPackedAcceleration::Pack(Sample, MaxAcceleration).Unpack(MaxAcceleration);
		const float Horizontal = FVector2D::Distance(FVector2D(Sample), FVector2D(Unpacked));
		const float Vertical = FMath::Abs(Sample.Z - Unpacked.Z);

		TestTrue(FString::Printf(TEXT("Horizontal error %.2f for %s"), Horizontal, *Sample.ToString()), Horizontal <= MaxHorizontalError());
		TestTrue(FString::Printf(TEXT("Vertical error %.2f for %s"), Vertical, *Sample.ToString()), Vertical <= MaxAcceleration / 127.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacPackedAccelerationEdgesTest, "Evac.Net.PackedAcceleration.Edges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacPackedAccelerationEdgesTest::RunTest(const FString& Parameters)
{
	using namespace EvacPackedAccelerationTests;

	// No input stays exactly zero: start and stop animations test for zero acceleration.
	TestTrue(TEXT("Zero stays zero"), FEvacPackedAcceleration::Pack(FVector::ZeroVector, MaxAcceleration).Unpack(MaxAcceleration).IsZero());

	// Values above the max are clamped instead of wrapping around.
	const FEvacPackedAcceleration TooStrong = FEvacPackedAcceleration::Pack(FVector(5.f * MaxAcceleration, 0.f, -5.f * MaxAcceleration),
		MaxAcceleration);
	TestEqual(TEXT("Strength clamps at 255"), static_cast<int32>(TooStrong.Strength), 255);
	TestEqual(TEXT("Vertical clamps at -127"), static_cast<int32>(TooStrong.Vertical), -127);

	// Just below a full turn wraps to heading 0, not to 256.
	const FVector AlmostFullTurn(MaxAcceleration * FMath::Cos(-0.001f), MaxAcceleration * FMath::Sin(-0.001f), 0.f);
	TestEqual(TEXT("Heading wraps"), static_cast<int32>(FEvacPackedAcceleration::Pack(AlmostFullTurn, MaxAcceleration).Heading), 0);

	// A broken max acceleration must not divide by zero.
	TestTrue(TEXT("Zero max acceleration"), FEvacPackedAcceleration::Pack(FVector(100.f, 0.f, 0.f), 0.f).Unpack(0.f).IsZero());
	return true;
}

#endif
