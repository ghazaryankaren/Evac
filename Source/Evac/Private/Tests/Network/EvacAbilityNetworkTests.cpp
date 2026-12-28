#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "AbilitySystemComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacCombatTypes.h"
#include "Combat/EvacDamageLibrary.h"
#include "Combat/EvacGameplayAbility_Dodge.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "EvacGameplayTags.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/StrongObjectPtr.h"

/** The guest's machine starts the cooldown of a predicted ability itself, so a refusal by the server has to take it back. */
TEST_CLASS_WITH_BASE_AND_FLAGS(RefusedAbility, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	/** On the guest's machine: when the last roll or throw before the refused one began, s. */
	float TimeBefore = 0.f;

	TEST_METHOD(RefusedRollLeavesNoCooldown)
	{
		RefuseOnServer();
		Network
			.ThenGuest(TEXT("The guest rolls"), [this](FState& State)
			{
				Roll(FindOwnSurvivor(State));
			})
			.UntilGuest(TEXT("After the refusal the guest may roll again"), [this](FState& State)
			{
				return FindOwnSurvivor(State)->GetLastDodgeTime() == TimeBefore;
			});
	}

	TEST_METHOD(RefusedThrowLeavesNoCooldown)
	{
		RefuseOnServer();
		Network
			.ThenGuest(TEXT("The guest throws"), [this](FState& State)
			{
				Throw(FindOwnSurvivor(State));
			})
			.UntilGuest(TEXT("After the refusal the guest may throw again"), [this](FState& State)
			{
				return FindOwnSurvivor(State)->GetLastGrenadeTime() == TimeBefore;
			});
	}

	void Roll(const AEvacSurvivorCharacter* Guest)
	{
		TimeBefore = Guest->GetLastDodgeTime();
		const FGameplayEventData Event = UEvacGameplayAbility_Dodge::MakeEvent(Guest, Guest->GetActorRotation().Yaw);
		Guest->GetAbilitySystemComponent()->HandleGameplayEvent(UE::Evac::GameplayTags::Event_Dodge, &Event);
		ASSERT_THAT(IsTrue(Guest->GetLastDodgeTime() > TimeBefore, TEXT("The roll is not predicted")));
	}

	void Throw(const AEvacSurvivorCharacter* Guest)
	{
		TimeBefore = Guest->GetLastGrenadeTime();
		Guest->GetAbilitySystemComponent()->AbilityLocalInputPressed(static_cast<int32>(EEvacAbilityInputID::Grenade));
		ASSERT_THAT(IsTrue(Guest->GetLastGrenadeTime() > TimeBefore, TEXT("The throw is not predicted")));
	}

	/** The server alone believes that the guest is getting up. Loose tags do not replicate, so the guest does not know. */
	void RefuseOnServer()
	{
		FindSurvivors();
		Network
			.UntilGuest(TEXT("The guest has its survivor on the ground"), [this](FState& State)
			{
				const AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
				return HasSettled(State, IsValid(Guest) && Guest->GetCharacterMovement()->IsMovingOnGround());
			})
			.ThenServer(TEXT("The server refuses every ability of the guest"), [this](FState& State)
			{
				ServerGuest->GetAbilitySystemComponent()->AddLooseGameplayTag(UE::Evac::GameplayTags::State_GettingUp);
			});
	}
};

/** What interrupts a swing is the kind of the hit, not what the attacker holds when it lands. */
TEST_CLASS_WITH_BASE_AND_FLAGS(SwingInterrupt, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	TStrongObjectPtr<UEvacWeaponDefinition> Wrench;

	BEFORE_EACH()
	{
		TEvacNetworkTest::Setup();
		Wrench.Reset(LoadObject<UEvacWeaponDefinition>(nullptr, TEXT("/Game/Evac/Equipment/DA_Weapon_PipeWrench.DA_Weapon_PipeWrench")));
		ASSERT_THAT(IsNotNull(Wrench.Get()));
	}

	TEST_METHOD(OnlyBlowInterruptsSwing)
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("Both hold wrenches"), [this](FState& State)
			{
				ServerHost->GetEquipment()->ArmWith(Wrench.Get());
				ServerGuest->GetEquipment()->ArmWith(Wrench.Get());
			})
			.UntilServer(TEXT("Both wrenches are out"), [this](FState& State)
			{
				return HasSettled(State, ServerHost->GetEquipment()->IsArmedWith(EEvacWeaponSlot::Melee)
					&& ServerGuest->GetEquipment()->IsArmedWith(EEvacWeaponSlot::Melee));
			})
			.ThenServer(TEXT("The guest's grenade does not stop the host's swing, a blow does"), [this](FState& State)
			{
				SwingAndGetHit();
			});
	}

	void SwingAndGetHit()
	{
		constexpr float Scratch = 1.f;
		UAbilitySystemComponent* Abilities = ServerHost->GetAbilitySystemComponent();
		Abilities->AbilityLocalInputPressed(static_cast<int32>(EEvacAbilityInputID::Attack));
		ASSERT_THAT(IsTrue(Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Attacking), TEXT("The host does not swing")));
		UEvacDamageLibrary::ApplyDamage(ServerGuest.Get(), ServerHost.Get(), Scratch, FHitResult(), /*OwnSideShare=*/ 1.f);
		ASSERT_THAT(IsTrue(Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Attacking), TEXT("A blast stops the swing")));
		UEvacDamageLibrary::ApplyDamage(ServerGuest.Get(), ServerHost.Get(), Scratch, FHitResult(), /*OwnSideShare=*/ 1.f,
			UE::Evac::GameplayTags::Damage_Melee);
		ASSERT_THAT(IsFalse(Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Attacking), TEXT("The blow is ignored")));
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
