#include "AI/EvacBotDefinition.h"
#include "AI/EvacReviveRules.h"
#include "AI/EvacVehicleRules.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacReviveChoiceTest, "Evac.AI.Bot.LiftOrFight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacReviveChoiceTest::RunTest(const FString& Parameters)
{
	UEvacBotDefinition* Bot = NewObject<UEvacBotDefinition>();
	Bot->ReviveCloseDistance = 350.f;
	Bot->ReviveLullTime = 3.f;
	Bot->ReviveMaxWait = 12.f;
	Bot->ReviveRiskHealth = 0.5f;
	Bot->ReviveAbortHealth = 0.35f;
	const auto Choose = [Bot](const FEvacReviveSituation& Now)
	{
		return FEvacReviveRules::Choose(Now, Bot);
	};
	const auto TestChoice = [this, &Choose](const TCHAR* What, const FEvacReviveSituation& Now, EEvacReviveChoice Expected)
	{
		TestTrue(What, Choose(Now) == Expected);
	};

	FEvacReviveSituation Alone;
	TestChoice(TEXT("Nobody about: it goes"), Alone, EEvacReviveChoice::Lift);
	Alone.SinceThreat = 0.3f;
	TestChoice(TEXT("The last one was there a moment ago: not yet"), Alone, EEvacReviveChoice::Fight);
	Alone.SinceThreat = 1.2f;
	TestChoice(TEXT("Gone for a second: it goes"), Alone, EEvacReviveChoice::Lift);

	FEvacReviveSituation Shot;
	Shot.Threats = 2;
	Shot.NearestThreat = 900.f;
	Shot.SinceHurt = 0.2f;
	Shot.HeldBack = 1.f;
	TestChoice(TEXT("Under fire: it fights first"), Shot, EEvacReviveChoice::Fight);
	Shot.SinceHurt = 30.f;
	TestChoice(TEXT("Nobody has shot at it yet, the player has just fallen: not a lull, it fights"), Shot, EEvacReviveChoice::Fight);
	Shot.HeldBack = 3.5f;
	TestChoice(TEXT("Quiet for long enough: it goes"), Shot, EEvacReviveChoice::LiftInLull);
	Shot.NearestThreat = 300.f;
	TestChoice(TEXT("Quiet, but an enemy stands over them: it fights"), Shot, EEvacReviveChoice::Fight);

	FEvacReviveSituation Waited;
	Waited.Threats = 1;
	Waited.NearestThreat = 1000.f;
	Waited.SinceHurt = 0.5f;
	Waited.HeldBack = 12.5f;
	Waited.HealthShare = 0.8f;
	TestChoice(TEXT("Waited its time, healthy: under fire"), Waited, EEvacReviveChoice::LiftAtRisk);
	Waited.HealthShare = 0.4f;
	TestChoice(TEXT("Waited its time, weak: it fights on"), Waited, EEvacReviveChoice::Fight);
	Waited.HealthShare = 0.8f;
	Waited.NearestThreat = 200.f;
	TestChoice(TEXT("Waited its time, but beaten right now: it fights on"), Waited, EEvacReviveChoice::Fight);
	Waited.SinceHurt = 5.f;
	TestChoice(TEXT("Somebody close who does nothing to it does not hold it for ever"), Waited, EEvacReviveChoice::LiftAtRisk);

	FEvacReviveSituation Lifting;
	Lifting.Threats = 1;
	Lifting.NearestThreat = 1000.f;
	Lifting.Doing = EEvacReviveChoice::Lift;
	Lifting.bLifting = true;
	Lifting.LiftLeft = 2.f;
	Lifting.SinceHurt = 0.3f;
	Lifting.HealthShare = 0.7f;
	TestChoice(TEXT("Shot at from afar over the fallen one: it holds on"), Lifting, EEvacReviveChoice::Lift);
	Lifting.HealthShare = 0.3f;
	TestChoice(TEXT("Little health left: it lets go"), Lifting, EEvacReviveChoice::Fight);
	Lifting.LiftLeft = 0.5f;
	TestChoice(TEXT("Almost up: it finishes"), Lifting, EEvacReviveChoice::Lift);
	Lifting.LiftLeft = 2.f;
	Lifting.HealthShare = 0.9f;
	Lifting.NearestThreat = 200.f;
	TestChoice(TEXT("Beaten at arm's length: it lets go"), Lifting, EEvacReviveChoice::Fight);

	FEvacReviveSituation Walking;
	Walking.Threats = 1;
	Walking.NearestThreat = 900.f;
	Walking.Doing = EEvacReviveChoice::Lift;
	TestChoice(TEXT("Somebody turned up on its way: the fight first"), Walking, EEvacReviveChoice::Fight);
	Walking.Doing = EEvacReviveChoice::LiftInLull;
	TestChoice(TEXT("It went in a lull, and it is quiet still: it goes on"), Walking, EEvacReviveChoice::LiftInLull);
	Walking.SinceHurt = 0.3f;
	TestChoice(TEXT("It went in a lull and is shot at on the way: back to the fight"), Walking, EEvacReviveChoice::Fight);
	Walking.Doing = EEvacReviveChoice::LiftAtRisk;
	TestChoice(TEXT("It went at its own risk: shots do not turn it back"), Walking, EEvacReviveChoice::LiftAtRisk);
	Walking.Threats = 0;
	Walking.SinceThreat = 0.1f;
	TestChoice(TEXT("They are gone on the way: it goes on"), Walking, EEvacReviveChoice::LiftAtRisk);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacVehicleNoticeTest, "Evac.AI.Enemy.NoticesVehicle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacVehicleNoticeTest::RunTest(const FString& Parameters)
{
	constexpr float Range = 10000.f;
	TestTrue(TEXT("Coming at 50 km/h from 95 m"), FEvacVehicleRules::ShouldNotice(9500.f, Range, 1390.f, 1390.f));
	TestFalse(TEXT("Not from 105 m"), FEvacVehicleRules::ShouldNotice(10500.f, Range, 1390.f, 1390.f));
	TestFalse(TEXT("Driving off 60 m away: let go"), FEvacVehicleRules::ShouldNotice(6000.f, Range, 1390.f, -1390.f));
	TestTrue(TEXT("Driving off 20 m away: after it"), FEvacVehicleRules::ShouldNotice(2000.f, Range, 1390.f, -1390.f));
	TestTrue(TEXT("Standing with its engine on 60 m away"), FEvacVehicleRules::ShouldNotice(6000.f, Range, 0.f, 0.f));
	TestTrue(TEXT("Once noticed, a little past the range still"), FEvacVehicleRules::ShouldKeepChasing(11000.f, Range));
	TestFalse(TEXT("But not far past it"), FEvacVehicleRules::ShouldKeepChasing(12000.f, Range));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacVehicleMeetingTest, "Evac.AI.Enemy.MeetsVehicle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacVehicleMeetingTest::RunTest(const FString& Parameters)
{
	const FVector Runner(0.0, 0.0, 0.0);
	constexpr float Run = 400.f;
	constexpr float Lead = 4.f;

	const FVector Standing(3000.0, 500.0, 0.0);
	TestEqual(TEXT("A standing vehicle: at it"),
		FEvacVehicleRules::GetMeetingPoint(Runner, Run, Standing, FVector::ZeroVector, Lead), Standing);

	// Crosses in front of the runner, 20 m away, at 36 km/h: both reach the meeting point at the same moment.
	const FVector Vehicle(-6000.0, 2000.0, 0.0);
	const FVector Velocity(1000.0, 0.0, 0.0);
	const FVector Meeting = FEvacVehicleRules::GetMeetingPoint(Runner, Run, Vehicle, Velocity, 60.f);
	TestEqual(TEXT("Cuts its way: nobody waits for the other"),
		FVector::Dist(Runner, Meeting) / Run, FVector::Dist(Vehicle, Meeting) / 1000.0, 0.01);
	TestTrue(TEXT("Ahead of it"), Meeting.X > Vehicle.X);

	// The same vehicle, but closer: it passes before the runner can get there, and the runner still runs to the road ahead of it.
	const FVector TooLate = FEvacVehicleRules::GetMeetingPoint(Runner, Run, FVector(-2500.0, 2000.0, 0.0), Velocity, 60.f);
	TestTrue(TEXT("Too fast to be met: ahead of where it is all the same"), TooLate.X > -2500.0 && TooLate.Y == 2000.0);

	const FVector Far(10000.0, 0.0, 0.0);
	const FVector Ahead = FEvacVehicleRules::GetMeetingPoint(Runner, Run, Far, FVector(-1400.0, 0.0, 0.0), Lead);
	TestEqual(TEXT("From far away no more than the lead ahead of it"), Ahead.X, 10000.0 - 1400.0 * Lead, 1.0);

	TestEqual(TEXT("Faster and driving off: at where it is"),
		FEvacVehicleRules::GetMeetingPoint(Runner, Run, Far, FVector(1400.0, 0.0, 0.0), Lead), Far);
	return true;
}

#endif
