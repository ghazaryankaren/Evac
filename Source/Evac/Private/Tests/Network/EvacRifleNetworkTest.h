#pragma once

#if WITH_EDITOR

#include "Tests/Network/EvacNetworkTest.h"

#if ENABLE_PIE_NETWORK_TEST

#include "AbilitySystemComponent.h"
#include "Combat/EvacCombatTypes.h"
#include "Equipment/EvacInventory.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "UObject/StrongObjectPtr.h"

/**
 * For tests in which the guest shoots: a loaded rifle in the guest's hands in an empty corner of the gym, the trigger, and the
 * magazine counts on both machines.
 */
template <typename InDerivedType, typename InAsserterType>
struct TEvacRifleNetworkTest : public TEvacNetworkTest<InDerivedType, InAsserterType>
{
	using FBase = TEvacNetworkTest<InDerivedType, InAsserterType>;
	using FState = typename FBase::FState;
	using FBase::Assert;
	using FBase::GetMagazineInHand;
	using FBase::Network;
	using FBase::ServerGuest;

	/** Strong, to survive the garbage collection when a map loads. */
	TStrongObjectPtr<UEvacWeaponDefinition> Rifle;

	TWeakObjectPtr<AEvacSurvivorCharacter> GuestSurvivor;
	FVector GuestSpot = FVector::ZeroVector;

	/** Magazine counts before the last shot or burst. */
	int32 ServerMagazine = 0;
	int32 GuestMagazine = 0;

	BEFORE_EACH()
	{
		FBase::Setup();
		Rifle.Reset(LoadObject<UEvacWeaponDefinition>(nullptr, FBase::RiflePath));
		ASSERT_THAT(IsNotNull(Rifle.Get(), TEXT("No rifle asset")));
	}

	/**
	 * The first steps of a test: the server places the guest at the spot with a rifle, and the guest's machine receives all of
	 * it.
	 */
	void ArmGuest()
	{
		FBase::FindSurvivors();
		Network
			.ThenServer(TEXT("The guest at the spot with a rifle"), [this](FState& State)
			{
				GiveRifleAtSpot();
			})
			.UntilGuest(TEXT("The guest's machine has it there, the rifle loaded and in hand"), [this](FState& State)
			{
				return IsArmedOnGuest(State);
			});
	}

	void GiveRifleAtSpot()
	{
		// On the floor, away from the starts, the vehicle and the crates.
		const FVector2D Corner(-1500.0, -1500.0);
		GuestSpot = FBase::PlaceAt(ServerGuest.Get(), Corner);
		int32 SpareLeft = 0;
		const FEvacWeaponRounds Rounds = FEvacInventoryRules::MakeNewRounds(Rifle.Get());
		ASSERT_THAT(IsTrue(ServerGuest->GetEquipment()->TakeFromFloor(Rifle.Get(), Rounds, SpareLeft), TEXT("No rifle")));
	}

	/** Polled. Also finds the guest's survivor on the guest's machine. */
	bool IsArmedOnGuest(const FState& State)
	{
		GuestSurvivor = FBase::FindOwnSurvivor(State);
		const bool bThere = FBase::IsAt(GuestSurvivor.Get(), GuestSpot);
		const bool bRifleInHand = bThere && GuestSurvivor->GetEquipment()->GetActiveWeapon() == Rifle.Get();
		return bRifleInHand && GetMagazineInHand(GuestSurvivor.Get()) > 0;
	}

	/** Fires one round. The last step ends when the server has counted the shot. */
	void FireOnce()
	{
		Network
			.ThenServer(TEXT("The server's magazine before the shot"), [this](FState& State)
			{
				NoteServerMagazine();
			})
			.ThenGuest(TEXT("The guest pulls the trigger once"), [this](FState& State)
			{
				ClickTrigger();
			})
			.UntilServer(TEXT("The server counts the shot"), [this](FState& State)
			{
				return ServerGuest.IsValid() && GetMagazineInHand(ServerGuest.Get()) == ServerMagazine - 1;
			});
	}

	void NoteServerMagazine()
	{
		ASSERT_THAT(IsTrue(ServerGuest.IsValid(), TEXT("The guest's survivor on the server is gone")));
		ServerMagazine = GetMagazineInHand(ServerGuest.Get());
	}

	/** Pressed and released in one frame, which gives one round from an automatic rifle. */
	void ClickTrigger()
	{
		ASSERT_THAT(IsTrue(GuestSurvivor.IsValid(), TEXT("The guest's survivor is gone")));
		GuestMagazine = GetMagazineInHand(GuestSurvivor.Get());
		PressTrigger(/*bDown=*/ true);
		PressTrigger(/*bDown=*/ false);
		ASSERT_THAT(AreEqual(GuestMagazine - 1, GetMagazineInHand(GuestSurvivor.Get()), TEXT("The shot is not predicted")));
	}

	/** Runs on the guest's machine and takes the same path as the player's input. */
	void PressTrigger(const bool bDown)
	{
		ASSERT_THAT(IsTrue(GuestSurvivor.IsValid(), TEXT("The guest's survivor is gone")));
		UAbilitySystemComponent* Abilities = GuestSurvivor->GetAbilitySystemComponent();
		const int32 Attack = static_cast<int32>(EEvacAbilityInputID::Attack);
		if (bDown)
		{
			Abilities->AbilityLocalInputPressed(Attack);
		}
		else
		{
			Abilities->AbilityLocalInputReleased(Attack);
		}
	}

	/**
	 * Whether the server's count has reached the guest and the guest shows exactly that. No shot may still be counted ahead of
	 * the server, because it would take the round twice.
	 */
	bool HasServerMagazine() const
	{
		if (!GuestSurvivor.IsValid() || !ServerGuest.IsValid())
		{
			return false;
		}
		return !GuestSurvivor->GetEquipment()->HasShotsInFlight()
			&& GetMagazineInHand(GuestSurvivor.Get()) == GetMagazineInHand(ServerGuest.Get());
	}
};

#endif // ENABLE_PIE_NETWORK_TEST

#endif // WITH_EDITOR
