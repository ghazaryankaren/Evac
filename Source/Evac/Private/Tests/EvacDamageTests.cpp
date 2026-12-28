#include "Combat/EvacCombatTypes.h"
#include "Combat/EvacDamageExecution.h"
#include "Combat/EvacHealthSet.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacDamageBetweenTeamsTest, "Evac.Combat.Damage.BetweenTeams",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacDamageBetweenTeamsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("An enemy takes the hit's damage"), UEvacDamageExecution::CalculateDamage(35.f, FEvacHitConditions()), 35.f);
	TestEqual(TEXT("A teammate takes none"), UEvacDamageExecution::CalculateDamage(35.f, { .bSameTeam = true }), 0.f);
	TestEqual(TEXT("A blast hurts its own side by its share"),
		UEvacDamageExecution::CalculateDamage(100.f, { .bSameTeam = true, .OwnSideShare = 0.5f }), 50.f);
	TestEqual(TEXT("The share is for the own side only"), UEvacDamageExecution::CalculateDamage(100.f, { .OwnSideShare = 0.5f }), 100.f);
	TestEqual(TEXT("Negative damage heals nobody"), UEvacDamageExecution::CalculateDamage(-10.f, FEvacHitConditions()), 0.f);
	TestEqual(TEXT("A dodging target takes none"), UEvacDamageExecution::CalculateDamage(35.f, { .bTargetInvulnerable = true }), 0.f);
	TestEqual(TEXT("An unaware enemy takes the first hit harder"),
		UEvacDamageExecution::CalculateDamage(35.f, { .UnawareMultiplier = 2.f }), 70.f);
	TestEqual(TEXT("A multiplier below one never weakens a hit"),
		UEvacDamageExecution::CalculateDamage(35.f, { .UnawareMultiplier = 0.5f }), 35.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacHealthAfterDamageTest, "Evac.Combat.Health.AfterDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacHealthAfterDamageTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("A hit takes its damage off"), UEvacHealthSet::GetHealthAfterDamage(100.f, 35.f, 100.f), 65.f);
	TestEqual(TEXT("Overkill stops at zero"), UEvacHealthSet::GetHealthAfterDamage(20.f, 50.f, 100.f), 0.f);
	TestEqual(TEXT("Negative damage changes nothing"), UEvacHealthSet::GetHealthAfterDamage(40.f, -5.f, 100.f), 40.f);
	TestEqual(TEXT("Health never exceeds the maximum"), UEvacHealthSet::GetHealthAfterDamage(150.f, 10.f, 100.f), 100.f);
	return true;
}

#endif
