#include "Combat/EvacStrike.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Misc/AutomationTest.h"
#include "Tests/EvacTestWorld.h"
#include "TimerManager.h"
#include "World/EvacExplosiveBarrel.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacBarrelChainTest, "Evac.Combat.BarrelChain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEvacBarrelChainTest::RunTest(const FString& Parameters)
{
	const FEvacTestWorld Test;
	constexpr float BlastRadius = 800.f;
	UStaticMesh* Body = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	// Puts a barrel that far along X. It is 100 cm wide, while its zone for vehicles reaches 130 cm from the middle.
	const auto AddBarrel = [&Test, Body](const float Along) -> const AEvacExplosiveBarrel*
	{
		const AEvacExplosiveBarrel* Barrel = Test.World->SpawnActor<AEvacExplosiveBarrel>(FVector(Along, 0.f, 0.f), FRotator::ZeroRotator);
		CastChecked<UStaticMeshComponent>(Barrel->GetRootComponent())->SetStaticMesh(Body);
		return Barrel;
	};
	const AEvacExplosiveBarrel* Touched = AddBarrel(BlastRadius + 30.f);
	const AEvacExplosiveBarrel* Beyond = AddBarrel(-BlastRadius - 80.f);
	// These barrels have no data for a blast of their own.
	AddExpectedMessagePlain(TEXT("goes off without hurting anyone"), ELogVerbosity::Warning);
	FEvacStrike::Blast(Test.World, FVector::ZeroVector, BlastRadius, /*Momentum=*/ 0.f, /*Ignored=*/ nullptr, /*By=*/ nullptr);
	// The first tick only starts the timers that were set before it, and they tick no more than once per frame.
	const TGuardValue<uint64> FrameGuard(GFrameCounter, GFrameCounter);
	for (int32 Frame = 0; Frame < 2; ++Frame)
	{
		++GFrameCounter;
		Test.World->GetTimerManager().Tick(1.f);
	}
	TestTrue(TEXT("A barrel touched by the blast goes off"), Touched->IsExploded());
	TestFalse(TEXT("A barrel out of its reach does not, even if its zone for vehicles is within"), Beyond->IsExploded());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacKnockTest, "Evac.Combat.KnockSpeed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacKnockTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("The heavier the slower"), FEvacStrike::GetKnockSpeed(1000.f, 10.f),
		FEvacStrike::GetKnockSpeed(1000.f, 20.f) * 2.f, 0.01f);
	TestTrue(TEXT("A light thing does not fly off like a shell"), FEvacStrike::GetKnockSpeed(1000000.f, 1.f) <= FEvacStrike::FastestKnock);
	TestEqual(TEXT("No mass, no push"), FEvacStrike::GetKnockSpeed(1000.f, 0.f), 0.f);
	return true;
}

#endif
