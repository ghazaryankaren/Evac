#include "Combat/EvacAimHistory.h"
#include "Combat/EvacGameplayAbility.h"
#include "Combat/EvacGameplayAbility_Dodge.h"
#include "Combat/EvacGameplayAbility_Reload.h"
#include "Combat/EvacGrenadeDefinition.h"
#include "Combat/EvacShotRules.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacShotPlausibleTest, "Evac.Combat.Shooting.HitPlausible",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacShotPlausibleTest::RunTest(const FString& Parameters)
{
	const FVector Eye(0.f, 0.f, 0.f);
	const FVector Aim(1.f, 0.f, 0.f);
	const float Range = 5000.f;
	const float MaxAngle = 12.f;

	TestTrue(TEXT("Straight ahead within reach"), FEvacShotRules::IsHitPlausible(Eye, Aim, FVector(2000.f, 0.f, 0.f), Range, MaxAngle));
	TestTrue(TEXT("Inside the angle"), FEvacShotRules::IsHitPlausible(Eye, Aim, FVector(2000.f, 300.f, 0.f), Range, MaxAngle));
	TestFalse(TEXT("Behind the shooter"), FEvacShotRules::IsHitPlausible(Eye, Aim, FVector(-2000.f, 0.f, 0.f), Range, MaxAngle));
	TestFalse(TEXT("Well off the aim"), FEvacShotRules::IsHitPlausible(Eye, Aim, FVector(2000.f, 1000.f, 0.f), Range, MaxAngle));
	TestFalse(TEXT("Beyond reach"), FEvacShotRules::IsHitPlausible(Eye, Aim, FVector(6000.f, 0.f, 0.f), Range, MaxAngle));
	TestTrue(TEXT("Just past reach, within the slack for movement"),
		FEvacShotRules::IsHitPlausible(Eye, Aim, FVector(5100.f, 0.f, 0.f), Range, MaxAngle));
	TestTrue(TEXT("Close up any angle passes (the camera sits behind the shoulder)"),
		FEvacShotRules::IsHitPlausible(Eye, Aim, FVector(100.f, 200.f, 0.f), Range, MaxAngle));

	TestEqual(TEXT("Aimed spread"), FEvacShotRules::GetSpreadDegrees(true, 2.5f, 0.5f), 0.5f);
	TestEqual(TEXT("Hip spread"), FEvacShotRules::GetSpreadDegrees(false, 2.5f, 0.5f), 2.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacFireRateTest, "Evac.Combat.Shooting.FireRate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacFireRateTest::RunTest(const FString& Parameters)
{
	constexpr float FireInterval = 0.1f;
	constexpr double Burst = 10.0;
	constexpr int32 FullRate = 100;
	for (const double FrameRate : { 20.0, 30.0, 45.0, 60.0, 85.0, 144.0 })
	{
		// The first shot comes with the press. Like the engine's timer, a later one waits for the first frame after its time.
		double DueTime = 0.0;
		double TimerEnd = FEvacShotRules::ScheduleNextShot(DueTime, 0.0, FireInterval);
		int32 Shots = 1;
		for (int32 Frame = 1; Frame / FrameRate < Burst; ++Frame)
		{
			const double Now = Frame / FrameRate;
			if (Now > TimerEnd)
			{
				TimerEnd = Now + FEvacShotRules::ScheduleNextShot(DueTime, Now, FireInterval);
				++Shots;
			}
		}
		TestTrue(FString::Printf(TEXT("%.0f frames a second: %d shots in ten seconds"), FrameRate, Shots),
			FMath::Abs(Shots - FullRate) <= 1);
	}

	// After a freeze the missed shots are not made up for.
	constexpr double Freeze = 2.0;
	double DueTime = FireInterval;
	const float Delay = FEvacShotRules::ScheduleNextShot(DueTime, Freeze, FireInterval);
	TestTrue(TEXT("At most one shot comes early after a freeze"), Delay > 0.f && DueTime >= Freeze);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacAimHistoryTest, "Evac.Combat.Shooting.AimHistory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacAimHistoryTest::RunTest(const FString& Parameters)
{
	constexpr double Step = 0.1;
	constexpr int32 Moves = 20;
	FEvacAimHistory History;
	TestEqual(TEXT("Nothing before the first move"), History.GetRecent(0.0).Num(), 0);
	double Now = 0.0;
	for (int32 Move = 0; Move < Moves; ++Move)
	{
		Now = Move * Step;
		FEvacAimHistory::FSample Sample;
		Sample.Time = Now;
		History.Add(Sample);
	}
	const TConstArrayView<FEvacAimHistory::FSample> Recent = History.GetRecent(Now);
	TestTrue(TEXT("The last moves are kept"), Recent.Num() > 1 && Recent.Last().Time == Now);
	TestTrue(TEXT("The older ones are not"), Recent.Num() > 0 && Now - Recent[0].Time <= FEvacAimHistory::KeptSeconds);
	const double Later = Now + FEvacAimHistory::KeptSeconds - Step / 2.0;
	TestEqual(TEXT("They run out without new moves too"), History.GetRecent(Later).Num(), 1);
	TestEqual(TEXT("Then nothing is left"), History.GetRecent(Later + Step).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacHeldOutShoulderTest, "Evac.Combat.Shooting.HeldOutShoulder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacHeldOutShoulderTest::RunTest(const FString& Parameters)
{
	const FVector Level = FEvacShotRules::GetHeldOutShoulder(0.f, false, 0);
	TestTrue(TEXT("On the right side, over the capsule's middle"), Level.Y > 0.0 && Level.Z > 30.0);
	TestTrue(TEXT("Looking down the chest bends ahead"), FEvacShotRules::GetHeldOutShoulder(-45.f, false, 0).X > Level.X + 5.0);
	TestTrue(TEXT("Looking up it goes back"), FEvacShotRules::GetHeldOutShoulder(45.f, false, 0).X < Level.X);
	TestTrue(TEXT("Crouched it is lower"), FEvacShotRules::GetHeldOutShoulder(0.f, true, 0).Z < Level.Z - 10.0);
	TestTrue(TEXT("Leaning left it goes left"), FEvacShotRules::GetHeldOutShoulder(0.f, false, -1).Y < 0.0);
	TestTrue(TEXT("Leaning right it goes farther right"), FEvacShotRules::GetHeldOutShoulder(0.f, false, 1).Y > Level.Y + 20.0);
	TestEqual(TEXT("The pitch of another machine's copy comes as 0 to 360"), FEvacShotRules::GetHeldOutShoulder(320.f, false, 0),
		FEvacShotRules::GetHeldOutShoulder(-40.f, false, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacReserveAmmoTest, "Evac.Combat.Shooting.ReserveAmmo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacReserveAmmoTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Empty magazine, plenty spare: a full magazine"), FEvacShotRules::GetRoundsToReload(0, 30, 90, false), 30);
	TestEqual(TEXT("Half a magazine: only what it lacks"), FEvacShotRules::GetRoundsToReload(18, 30, 90, false), 12);
	TestEqual(TEXT("Few spare: all of them"), FEvacShotRules::GetRoundsToReload(0, 30, 7, false), 7);
	TestEqual(TEXT("None spare: nothing"), FEvacShotRules::GetRoundsToReload(0, 30, 0, false), 0);
	TestEqual(TEXT("Full magazine: nothing"), FEvacShotRules::GetRoundsToReload(30, 30, 90, false), 0);
	TestEqual(TEXT("Unlimited (AI): what it lacks, whatever is spare"), FEvacShotRules::GetRoundsToReload(5, 30, 0, true), 25);
	TestEqual(TEXT("A box adds its rounds"), FEvacShotRules::GetSpareAfterBox(40, 60, 180), 100);
	TestEqual(TEXT("A box stops at the limit"), FEvacShotRules::GetSpareAfterBox(150, 60, 180), 180);
	TestEqual(TEXT("Over the limit already: the box takes nothing away"), FEvacShotRules::GetSpareAfterBox(200, 60, 180), 200);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacLootRoundsTest, "Evac.Combat.Shooting.LootRounds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacLootRoundsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Room for all: nothing stays in the dropped rifle"), FEvacShotRules::GetLootLeftAfterTaking(40, 30, 180), 0);
	TestEqual(TEXT("Room for some: the rest stays in it"), FEvacShotRules::GetLootLeftAfterTaking(170, 30, 180), 20);
	TestEqual(TEXT("No room: all of it stays"), FEvacShotRules::GetLootLeftAfterTaking(180, 30, 180), 30);
	int32 Magazine = -1;
	int32 Spare = -1;
	FEvacShotRules::SplitLootRounds(30, 30, Magazine, Spare);
	TestTrue(TEXT("Taken without a rifle: one magazine, nothing spare"), Magazine == 30 && Spare == 0);
	FEvacShotRules::SplitLootRounds(45, 30, Magazine, Spare);
	TestTrue(TEXT("More than a magazine: the rest is spare"), Magazine == 30 && Spare == 15);
	FEvacShotRules::SplitLootRounds(12, 30, Magazine, Spare);
	TestTrue(TEXT("Less than a magazine: all in the magazine"), Magazine == 12 && Spare == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacReloadReportTest, "Evac.Combat.Shooting.ReloadReport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacReloadReportTest::RunTest(const FString& Parameters)
{
	constexpr float Tolerance = UEvacGameplayAbility_Reload::LateTolerance;
	TestTrue(TEXT("The report arrives with the server's timer"), FEvacAbilityClock::IsOver(2.2f, 2.2f, Tolerance));
	TestTrue(TEXT("A little before it (jitter) still counts"), FEvacAbilityClock::IsOver(2.0f, 2.2f, Tolerance));
	TestFalse(TEXT("Far too early does not (a cut or a cheat)"), FEvacAbilityClock::IsOver(1.0f, 2.2f, Tolerance));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacDodgeCooldownTest, "Evac.Combat.Dodge.Cooldown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacDodgeCooldownTest::RunTest(const FString& Parameters)
{
	constexpr float Tolerance = UEvacGameplayAbility_Dodge::ServerCooldownTolerance;
	TestFalse(TEXT("Player: not before the cooldown"), FEvacAbilityClock::IsOver(0.7f, 0.8f, /*ServerTolerance=*/ 0.f));
	TestTrue(TEXT("Player: after it"), FEvacAbilityClock::IsOver(0.8f, 0.8f, /*ServerTolerance=*/ 0.f));
	TestTrue(TEXT("Server: a little early still passes (its clock started one trip later)"),
		FEvacAbilityClock::IsOver(0.7f, 0.8f, Tolerance));
	TestFalse(TEXT("Server: far too early does not"), FEvacAbilityClock::IsOver(0.4f, 0.8f, Tolerance));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacGrenadeThrowChoiceTest, "Evac.Combat.Grenade.ThrowChoice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacGrenadeThrowChoiceTest::RunTest(const FString& Parameters)
{
	UEvacGrenadeDefinition* Grenade = NewObject<UEvacGrenadeDefinition>();
	UAnimMontage* Additive = NewObject<UAnimMontage>();
	UAnimMontage* Arm = NewObject<UAnimMontage>();
	Grenade->ThrowMontage = Additive;
	TestTrue(TEXT("No arm throw yet: the additive one in any hands"), Grenade->GetThrowMontage(false) == Additive);
	Grenade->ArmThrowMontage = Arm;
	TestTrue(TEXT("Rifle in the hands: the additive throw"), Grenade->GetThrowMontage(true) == Additive);
	TestTrue(TEXT("No rifle: the arm throw"), Grenade->GetThrowMontage(false) == Arm);
	TestTrue(TEXT("Both are throws"), Grenade->IsThrowMontage(Additive) && Grenade->IsThrowMontage(Arm));
	TestFalse(TEXT("Another montage is not"), Grenade->IsThrowMontage(NewObject<UAnimMontage>()));
	TestFalse(TEXT("Nor is none"), Grenade->IsThrowMontage(nullptr));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacFriendInLineTest, "Evac.Combat.Shooting.FriendInLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacFriendInLineTest::RunTest(const FString& Parameters)
{
	// Locations from a real fight on the pad: the bot, and the brute that attacks the player.
	const FVector Bot(50034.0, -252.0, 399.0);
	const FVector Brute(50495.0, -345.0, 399.0);
	TestTrue(TEXT("The player before the brute is in the line"),
		FEvacShotRules::IsInLine(Bot, Brute, FVector(50411.0, -342.0, 399.0), 60.f));
	TestFalse(TEXT("Two steps aside they are not"), FEvacShotRules::IsInLine(Bot, Brute, FVector(50411.0, -470.0, 399.0), 60.f));
	TestFalse(TEXT("Behind the target they do not matter"), FEvacShotRules::IsInLine(Bot, Brute, FVector(50600.0, -366.0, 399.0), 60.f));
	TestFalse(TEXT("Nor behind the shooter"), FEvacShotRules::IsInLine(Bot, Brute, FVector(49900.0, -225.0, 399.0), 60.f));
	TestFalse(TEXT("Nor a floor lower"), FEvacShotRules::IsInLine(Bot, Brute, FVector(50411.0, -342.0, 99.0), 60.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacGrenadeDamageTest, "Evac.Combat.Grenade.DamageByDistance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacGrenadeDamageTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Full damage at the center"), UEvacGrenadeDefinition::GetDamageAt(0.f, 500.f, 100.f, nullptr), 100.f);
	TestEqual(TEXT("Half way, half (linear without a curve)"), UEvacGrenadeDefinition::GetDamageAt(250.f, 500.f, 100.f, nullptr), 50.f);
	TestEqual(TEXT("None at the edge"), UEvacGrenadeDefinition::GetDamageAt(500.f, 500.f, 100.f, nullptr), 0.f);
	TestEqual(TEXT("None outside"), UEvacGrenadeDefinition::GetDamageAt(800.f, 500.f, 100.f, nullptr), 0.f);

	// The curve keeps the blast strong near the center and drops at the edge.
	FRichCurve Curve;
	Curve.AddKey(0.f, 1.f);
	Curve.AddKey(0.4f, 0.9f);
	Curve.AddKey(1.f, 0.f);
	TestTrue(TEXT("With the curve: strong near the center"), UEvacGrenadeDefinition::GetDamageAt(100.f, 500.f, 100.f, &Curve) > 90.f);
	TestTrue(TEXT("With the curve: weak near the edge"), UEvacGrenadeDefinition::GetDamageAt(480.f, 500.f, 100.f, &Curve) < 10.f);
	return true;
}

#endif
