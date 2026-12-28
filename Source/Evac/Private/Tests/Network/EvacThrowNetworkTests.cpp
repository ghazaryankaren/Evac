#include "Tests/Network/EvacRifleNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "AbilitySystemComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Combat/EvacCombatTypes.h"
#include "Combat/EvacGameplayAbility_Dodge.h"
#include "Combat/EvacGrenade.h"
#include "Combat/EvacGrenadeDefinition.h"
#include "Combat/EvacThrowPreviewComponent.h"
#include "EvacGameplayTags.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/UnrealType.h"
#include "Waves/EvacGameplayAbility_SignalSmoke.h"
#include "Waves/EvacHoldPoint.h"
#include "Waves/EvacSignalSmoke.h"
#include "Waves/EvacSignalSmokeDefinition.h"

namespace EvacThrowNetworkTests
{
	const TCHAR* const GrenadePath = TEXT("/Game/Evac/Combat/DA_Grenade_G67.DA_Grenade_G67");
	const TCHAR* const SmokePath = TEXT("/Game/Evac/Effects/SignalSmoke/DA_SignalSmoke.DA_SignalSmoke");

	/** Over the open floor, away from the survivors, cm. */
	const FVector From(-1500.0, 1500.0, 300.0);

	/** Along the floor and up, cm/s: in the air for almost two seconds. */
	const FVector Velocity(-800.0, 0.0, 800.0);

	/** Along the floor, cm/s. */
	constexpr double LeastSpeed = 100.0;

	/** The most that the grenade may miss the end of the drawn path by, cm. The two advance in different time steps. */
	constexpr double PreviewError = 15.0;
}

/** The server owns the flight of a thrown object. Between two updates the copy on another machine must keep flying by itself. */
TEST_CLASS_WITH_BASE_AND_FLAGS(ThrownThings, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	TEST_METHOD(GrenadeFliesOnGuest)
	{
		CheckFlight<AEvacGrenade, UEvacGrenadeDefinition>(EvacThrowNetworkTests::GrenadePath);
	}

	TEST_METHOD(SmokeFliesOnGuest)
	{
		CheckFlight<AEvacSignalSmoke, UEvacSignalSmokeDefinition>(EvacThrowNetworkTests::SmokePath);
	}

	/** The drawn path is calculated apart from the grenade's own movement, so a change to one of them could part the two. */
	TEST_METHOD(GrenadeEndsWherePreviewShows)
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("It is thrown"), [this](FState& State)
			{
				ThrowAsShown(State);
			})
			.UntilServer(TEXT("It goes off"), [this](FState& State)
			{
				return HasGoneOff(State);
			})
			.ThenServer(TEXT("The drawn path ends there"), [this](FState& State)
			{
				const double Error = FVector::Dist(ShownEnd, RealEnd);
				ASSERT_THAT(IsTrue(Error < EvacThrowNetworkTests::PreviewError, FString::Printf(TEXT("%.1f cm away"), Error)));
			});
	}

	void ThrowAsShown(const FState& State)
	{
		const UEvacGrenadeDefinition* Grenade = LoadObject<UEvacGrenadeDefinition>(nullptr, EvacThrowNetworkTests::GrenadePath);
		const FEvacThrowPath Shown = FEvacThrowPath::Predict(State.World, EvacThrowNetworkTests::From, EvacThrowNetworkTests::Velocity,
			Grenade, /*Thrower=*/ nullptr);
		ShownEnd = Shown.End;
		Throw<AEvacGrenade>(State, Grenade);
	}

	bool HasGoneOff(const FState& State)
	{
		const AEvacGrenade* Grenade = FindOnly<AEvacGrenade>(State);
		if (!IsValid(Grenade))
		{
			return false;
		}
		RealEnd = Grenade->GetActorLocation();
		// Only a grenade that has gone off has a limited life.
		return Grenade->GetLifeSpan() > 0.f;
	}

	/** The grenade leaves the hand on time no matter what the body plays, so a roll must not cut the throw. */
	TEST_METHOD(NoRollDuringThrow)
	{
		FindSurvivors();
		Network
			.UntilGuest(TEXT("The guest has its survivor on the ground"), [this](FState& State)
			{
				const AEvacSurvivorCharacter* Survivor = FindOwnSurvivor(State);
				return HasSettled(State, IsValid(Survivor) && Survivor->GetCharacterMovement()->IsMovingOnGround());
			})
			.ThenGuest(TEXT("The guest throws and presses the roll"), [this](FState& State)
			{
				PressRollInThrow(State);
			});
	}

	void PressRollInThrow(const FState& State)
	{
		const AEvacSurvivorCharacter* Survivor = FindOwnSurvivor(State);
		ASSERT_THAT(IsTrue(IsValid(Survivor->GetSurvivor()->DodgeMontage), TEXT("This survivor cannot roll at all")));
		UAbilitySystemComponent* Abilities = Survivor->GetAbilitySystemComponent();
		Abilities->AbilityLocalInputPressed(static_cast<int32>(EEvacAbilityInputID::Grenade));
		ASSERT_THAT(IsTrue(Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Throwing), TEXT("The guest does not throw")));
		const FGameplayEventData Roll = UEvacGameplayAbility_Dodge::MakeEvent(Survivor, Survivor->GetActorRotation().Yaw);
		Abilities->HandleGameplayEvent(UE::Evac::GameplayTags::Event_Dodge, &Roll);
		ASSERT_THAT(IsFalse(Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Dodging), TEXT("The roll cuts the throw")));
	}

	template <typename InActorType, typename InDefinitionType>
	void CheckFlight(const TCHAR* DefinitionPath)
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("It is thrown"), [this, DefinitionPath](FState& State)
			{
				Throw<InActorType>(State, LoadObject<InDefinitionType>(nullptr, DefinitionPath));
			})
			.UntilGuest(TEXT("The guest's copy has the speed of the throw"), [this](FState& State)
			{
				const InActorType* Copy = FindOnly<InActorType>(State);
				return IsValid(Copy) && Copy->GetVelocity().Size2D() > EvacThrowNetworkTests::LeastSpeed;
			});
	}

	template <typename InActorType, typename InDefinitionType>
	void Throw(const FState& State, const InDefinitionType* Definition)
	{
		const FTransform Start(EvacThrowNetworkTests::From);
		InActorType* Thing = State.World->SpawnActorDeferred<InActorType>(InActorType::StaticClass(), Start);
		ASSERT_THAT(IsTrue(IsValid(Definition) && IsValid(Thing), TEXT("Nothing to throw")));
		Thing->Launch(Definition, EvacThrowNetworkTests::Velocity);
		Thing->FinishSpawning(Start);
	}

	/** Where the drawn path ends, and where the grenade went off. */
	FVector ShownEnd = FVector::ZeroVector;
	FVector RealEnd = FVector::ZeroVector;
};

/** The server starts the throw of the signal smoke, so on the guest's machine it may end by the server's word alone. */
TEST_CLASS_WITH_BASE_AND_FLAGS(SmokeCall, TEXT("EvacNet"), TEvacRifleNetworkTest, NetworkTestContext)
{
	/** The gym has no hold point. */
	virtual const TCHAR* GetMapPackage() const override
	{
		return TEXT("/Game/Evac/Tests/L_WaveTest");
	}

	/** The trigger pressed in the middle of the throw does not cut it, and fires as soon as it is over. */
	TEST_METHOD(HeldFireStartsAfterSmoke)
	{
		ArmGuest();
		Network
			.ThenGuest(TEXT("The guest's hold point has the smoke"), [this](FState& State)
			{
				ASSERT_THAT(IsNotNull(GetPadWithSmoke(State)));
			})
			.ThenServer(TEXT("The guest is to throw it"), [this](FState& State)
			{
				NoteServerMagazine();
				CallSmoke(State);
			})
			.UntilGuest(TEXT("The guest throws"), [this](FState& State)
			{
				return IsGuestThrowing();
			})
			.ThenGuest(TEXT("The guest holds the trigger"), [this](FState& State)
			{
				HoldTriggerInThrow();
			})
			.UntilServer(TEXT("The server counts the shots after the throw"), [this](FState& State)
			{
				return ServerGuest.IsValid() && GetMagazineInHand(ServerGuest.Get()) < ServerMagazine;
			});
	}

	/** The hold point of this map marks no landing spot. The machines are given the smoke here, without a whole hold and its waves. */
	static AEvacHoldPoint* GetPadWithSmoke(const FState& State)
	{
		AEvacHoldPoint* Pad = FindOnly<AEvacHoldPoint>(State);
		const FObjectPropertyBase* Smoke = FindFProperty<FObjectPropertyBase>(AEvacHoldPoint::StaticClass(), TEXT("SignalSmoke"));
		if (IsValid(Pad) && Smoke != nullptr)
		{
			Smoke->SetObjectPropertyValue_InContainer(Pad,
				LoadObject<UEvacSignalSmokeDefinition>(nullptr, EvacThrowNetworkTests::SmokePath));
		}
		return Pad;
	}

	void CallSmoke(const FState& State)
	{
		FGameplayAbilitySpec Throw(UEvacGameplayAbility_SignalSmoke::StaticClass(), /*InLevel=*/ 1, INDEX_NONE, GetPadWithSmoke(State));
		const bool bThrows = ServerGuest->GetAbilitySystemComponent()->GiveAbilityAndActivateOnce(Throw).IsValid();
		ASSERT_THAT(IsTrue(bThrows, TEXT("The server starts no throw")));
	}

	bool IsGuestThrowing() const
	{
		return GuestSurvivor.IsValid()
			&& GuestSurvivor->GetAbilitySystemComponent()->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Throwing);
	}

	void HoldTriggerInThrow()
	{
		GuestMagazine = GetMagazineInHand(GuestSurvivor.Get());
		PressTrigger(/*bDown=*/ true);
		ASSERT_THAT(AreEqual(GuestMagazine, GetMagazineInHand(GuestSurvivor.Get()), TEXT("The shot cuts the throw")));
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
