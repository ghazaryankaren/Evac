#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "AbilitySystemComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacAimComponent.h"
#include "Combat/EvacCombatTypes.h"
#include "Equipment/EvacInventory.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "UObject/StrongObjectPtr.h"

/** Each player sees the other one raise the gun and lean out. */
TEST_CLASS_WITH_BASE_AND_FLAGS(AimPose, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	/** Strong, to survive the garbage collection when a map loads. */
	TStrongObjectPtr<UEvacWeaponDefinition> Rifle;

	BEFORE_EACH()
	{
		TEvacNetworkTest::Setup();
		Rifle.Reset(LoadObject<UEvacWeaponDefinition>(nullptr, RiflePath));
		ASSERT_THAT(IsNotNull(Rifle.Get(), TEXT("No rifle asset")));
	}

	TEST_METHOD(GuestSeesHostAimAndLean)
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("The host takes a rifle"), [this](FState& State)
			{
				GiveHostRifle();
			})
			.UntilGuest(TEXT("The guest sees it in the host's hands"), [this](FState& State)
			{
				const AEvacSurvivorCharacter* Host = FindCopy(State.World, ServerHost);
				return IsValid(Host) && Host->GetEquipment()->GetActiveWeapon() == Rifle.Get();
			})
			.ThenServer(TEXT("The host aims and leans out"), [this](FState& State)
			{
				PressAim(/*bDown=*/ true);
				ServerHost->GetAim()->SetLean(1);
			})
			.UntilGuest(TEXT("The guest sees both"), [this](FState& State)
			{
				return IsHostAimingAt(State, /*Lean=*/ 1);
			})
			.ThenServer(TEXT("The host stands upright and still aims"), [this](FState& State)
			{
				ServerHost->GetAim()->SetLean(0);
			})
			.UntilGuest(TEXT("The guest sees that"), [this](FState& State)
			{
				return IsHostAimingAt(State, /*Lean=*/ 0);
			})
			.ThenServer(TEXT("The host lowers the gun"), [this](FState& State)
			{
				PressAim(/*bDown=*/ false);
			})
			.UntilGuest(TEXT("The guest sees that too"), [this](FState& State)
			{
				const AEvacSurvivorCharacter* Host = FindCopy(State.World, ServerHost);
				return IsValid(Host) && !Host->IsAimingDownSights();
			});
	}

	void GiveHostRifle()
	{
		int32 SpareLeft = 0;
		const FEvacWeaponRounds Rounds = FEvacInventoryRules::MakeNewRounds(Rifle.Get());
		ASSERT_THAT(IsTrue(ServerHost->GetEquipment()->TakeFromFloor(Rifle.Get(), Rounds, SpareLeft), TEXT("No rifle")));
	}

	/** Takes the same path as the player's input. */
	void PressAim(const bool bDown)
	{
		ASSERT_THAT(IsTrue(ServerHost.IsValid(), TEXT("The host's survivor is gone")));
		UAbilitySystemComponent* Abilities = ServerHost->GetAbilitySystemComponent();
		const int32 Aim = static_cast<int32>(EEvacAbilityInputID::Aim);
		if (bDown)
		{
			Abilities->AbilityLocalInputPressed(Aim);
		}
		else
		{
			Abilities->AbilityLocalInputReleased(Aim);
		}
	}

	/** On the guest's machine. GetLean is 0 for a survivor who does not aim, so the aim is checked on its own. */
	bool IsHostAimingAt(const FState& State, const int32 Lean) const
	{
		const AEvacSurvivorCharacter* Host = FindCopy(State.World, ServerHost);
		return IsValid(Host) && Host->IsAimingDownSights() && Host->GetLean() == Lean;
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
