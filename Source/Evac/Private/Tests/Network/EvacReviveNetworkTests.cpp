#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Combat/EvacCombatTypes.h"
#include "Combat/EvacHealthSet.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "EvacGameplayTags.h"
#include "GameFramework/PlayerStart.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionComponent.h"

namespace EvacReviveNetworkTests
{
	/** An empty corner of the gym, on the floor, away from the starts, the vehicle and the crates. */
	const FVector2D FallSpot(-1500.0, 1500.0);

	/** How far from the revive spot on the body the host stands when the hold begins, cm. Within reach of the revive. */
	constexpr double LiftDistance = 90.0;

	/** How long to wait past the end of the hold, game time, s. */
	constexpr double AfterHoldSeconds = 1.0;

	/** A revived survivor regenerates health, so the check may come this long after the revive, s. */
	constexpr float HealedSeconds = 2.f;

	/** Timeout, s: the body falls as a ragdoll and can be revived once it lies still, and a hold lasts a few seconds. */
	constexpr double FallSeconds = 20.0;

	/** How far the guest turns away from the direction of their start before they fall, degrees. */
	constexpr float LookAway = 120.f;

	/** Where the host goes after the revive, far enough for the bot to follow. */
	const FVector2D FarSpot(500.0, 1500.0);

	/** A bot that has walked this far is following the host, cm. */
	constexpr double FollowDistance = 300.0;
}

/**
 * The guest goes down from the game's own damage and lies on both machines. The host holds the revive, and the guest stands up
 * with a share of their health. A hold that the host releases early revives no one.
 */
TEST_CLASS_WITH_BASE_AND_FLAGS(Revive, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	FVector GuestSpot = FVector::ZeroVector;

	/** The server's world time when the hold ended early, s. */
	double LetGoTime = 0.0;

	bool bLiftedAnyway = false;

	TEST_METHOD(HostLiftsFallenGuest)
	{
		KnockGuestDown();
		Network
			.ThenServer(TEXT("The host holds the lift"), [this](FState& State)
			{
				StartLift();
			})
			.UntilServer(TEXT("The guest stands on the server"), [this](FState& State)
			{
				return ServerGuest.IsValid() && !ServerGuest->IsDead();
			}, EvacReviveNetworkTests::FallSeconds)
			.ThenServer(TEXT("With the survivor's share of health"), [this](FState& State)
			{
				CheckLiftedHealth();
			})
			.UntilGuest(TEXT("The guest stands on its machine"), [this](FState& State)
			{
				return IsGuestUpOnGuest(State);
			});
	}

	TEST_METHOD(LetGoHoldLiftsNobody)
	{
		KnockGuestDown();
		Network
			.ThenServer(TEXT("The host holds the lift"), [this](FState& State)
			{
				StartLift();
			})
			// Proves that the hold began before it is released.
			.UntilServer(TEXT("The hold runs"), [this](FState& State)
			{
				return ServerGuest.IsValid() && ServerGuest->GetReviveSpot()->GetCurrentUser() == ServerHost.Get();
			})
			.ThenServer(TEXT("The host lets go"), [this](FState& State)
			{
				LetGo(State);
			})
			.UntilServer(TEXT("The whole hold has passed"), [this](FState& State)
			{
				return HasHoldPassed(State);
			}, EvacReviveNetworkTests::FallSeconds)
			.ThenServer(TEXT("The guest still lies, the spot is free"), [this](FState& State)
			{
				CheckNotLifted();
			});
	}

	/** The bot starts in a body that lies, and has to act once somebody lifts it. */
	TEST_METHOD(BotFollowsAfterGuestLeftLying)
	{
		KnockGuestDown();
		Network
			.ThenGuest(TEXT("The guest leaves"), [this](FState& State)
			{
				GEngine->Exec(State.World, TEXT("disconnect"));
			})
			.UntilServer(TEXT("A bot has the survivor"), [this](FState& State)
			{
				return ServerGuest.IsValid() && ServerGuest->IsBot();
			})
			.ThenServer(TEXT("The host holds the lift"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(ServerGuest->IsDead(), TEXT("The bot stood up by itself")));
				StartLift();
			})
			.UntilServer(TEXT("The bot stands"), [this](FState& State)
			{
				return ServerGuest.IsValid() && !ServerGuest->IsDead() && !ServerGuest->IsGettingUp();
			}, EvacReviveNetworkTests::FallSeconds)
			.ThenServer(TEXT("The host goes away"), [this](FState& State)
			{
				GuestSpot = ServerGuest->GetActorLocation();
				PlaceAt(ServerHost.Get(), EvacReviveNetworkTests::FarSpot);
			})
			.UntilServer(TEXT("The bot follows"), [this](FState& State)
			{
				return ServerGuest.IsValid()
					&& FVector::Dist2D(ServerGuest->GetActorLocation(), GuestSpot) > EvacReviveNetworkTests::FollowDistance;
			}, EvacReviveNetworkTests::FallSeconds);
	}

	/** Both players go down, and the game returns them to their starts. */
	TEST_METHOD(ReturnedGuestLooksAhead)
	{
		FindSurvivors();
		Network
			.ThenGuest(TEXT("The guest looks away"), [this](FState& State)
			{
				LookAwayFromStart(State);
			})
			.ThenServer(TEXT("Both take a deadly hit"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(HitDeadly(ServerGuest.Get()) && HitDeadly(ServerHost.Get()), TEXT("A hit was refused")));
			})
			.UntilGuest(TEXT("The guest is down on its machine"), [this](FState& State)
			{
				const AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
				return IsValid(Guest) && Guest->IsDead();
			})
			.UntilGuest(TEXT("The guest stands and looks ahead on its machine"), [this](FState& State)
			{
				return IsGuestUpOnGuest(State) && GetLookFromStart(State) < 1.f;
			}, EvacReviveNetworkTests::FallSeconds);
	}

	/** The body does not turn while it lies and gets up. After another fall during the get-up it must still be able to turn again. */
	TEST_METHOD(BodyTurnsAfterFallInGetUp)
	{
		KnockGuestDown();
		RaiseGuest();
		Network
			.ThenServer(TEXT("Another deadly hit during the get-up"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(ServerGuest.IsValid() && ServerGuest->IsGettingUp(), TEXT("The get-up was over already")));
				ASSERT_THAT(IsTrue(HitDeadly(ServerGuest.Get()), TEXT("The hit was refused")));
			})
			.ThenServer(TEXT("The first get-up no longer plays"), [this](FState& State)
			{
				CheckNoMontageOnGuest();
			})
			.UntilServer(TEXT("The guest lies still again"), [this](FState& State)
			{
				return ServerGuest.IsValid() && ServerGuest->IsDead() && ServerGuest->GetReviveSpot()->IsInteractionEnabled();
			}, EvacReviveNetworkTests::FallSeconds);
		RaiseGuest();
		Network
			.UntilGuest(TEXT("The guest is up on its machine"), [this](FState& State)
			{
				return IsGuestUpOnGuest(State) && !FindOwnSurvivor(State)->IsGettingUp();
			}, EvacReviveNetworkTests::FallSeconds)
			.ThenGuest(TEXT("The guest looks aside"), [this](FState& State)
			{
				LookAside(State);
			})
			.UntilServer(TEXT("The body turns there on the server"), [this](FState& State)
			{
				return FacesAside(ServerGuest.Get());
			})
			.UntilGuest(TEXT("And on the guest's machine"), [this](FState& State)
			{
				return FacesAside(FindOwnSurvivor(State));
			});
	}

	void CheckNoMontageOnGuest()
	{
		const UAnimInstance* Animation = ServerGuest.IsValid() ? ServerGuest->GetMesh()->GetAnimInstance() : nullptr;
		ASSERT_THAT(IsNotNull(Animation, TEXT("The guest has no animation on the server")));
		ASSERT_THAT(IsFalse(Animation->Montage_IsActive(nullptr), TEXT("The montage plays on under the ragdoll")));
	}

	/** A throw montage would cut the get-up short. */
	TEST_METHOD(NoThrowDuringGetUp)
	{
		KnockGuestDown();
		RaiseGuest();
		Network.ThenGuest(TEXT("The guest presses the throw and does not throw"), [this](FState& State)
		{
			PressThrowInGetUp(State);
		});
	}

	void PressThrowInGetUp(const FState& State)
	{
		const AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
		ASSERT_THAT(IsNotNull(Guest, TEXT("The guest has no survivor")));
		ASSERT_THAT(IsTrue(Guest->IsGettingUp(), TEXT("The get-up was over already")));
		UAbilitySystemComponent* Abilities = Guest->GetAbilitySystemComponent();
		Abilities->AbilityLocalInputPressed(static_cast<int32>(EEvacAbilityInputID::Grenade));
		ASSERT_THAT(IsFalse(Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Throwing), TEXT("The guest throws")));
	}

	/** On the guest's machine: how far the guest's view is from the direction of the starts, the same for all on this map, degrees. */
	static float GetLookFromStart(const FState& State)
	{
		const APlayerController* Player = State.World->GetFirstPlayerController();
		const TActorIterator<APlayerStart> Start(State.World);
		if (!IsValid(Player) || !Start)
		{
			return UE_BIG_NUMBER;
		}
		return FMath::Abs(FMath::FindDeltaAngleDegrees(static_cast<float>(Start->GetActorRotation().Yaw),
			static_cast<float>(Player->GetControlRotation().Yaw)));
	}

	void LookAwayFromStart(const FState& State)
	{
		APlayerController* Player = State.World->GetFirstPlayerController();
		const TActorIterator<APlayerStart> Start(State.World);
		ASSERT_THAT(IsTrue(IsValid(Player) && !!Start, TEXT("No player or no start on the guest's machine")));
		Player->SetControlRotation(FRotator(0.f, Start->GetActorRotation().Yaw + EvacReviveNetworkTests::LookAway, 0.f));
	}

	/** The guest stands in an empty corner, takes a deadly hit and lies still on both machines, ready to be revived. */
	void KnockGuestDown()
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("The guest to the corner"), [this](FState& State)
			{
				GuestSpot = PlaceAt(ServerGuest.Get(), EvacReviveNetworkTests::FallSpot);
			})
			.UntilGuest(TEXT("The guest's machine has it there"), [this](FState& State)
			{
				return IsAt(FindOwnSurvivor(State), GuestSpot);
			})
			.ThenServer(TEXT("A deadly hit"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(HitDeadly(ServerGuest.Get()), TEXT("The hit was refused")));
			})
			.UntilServer(TEXT("The guest is down and lies still on the server"), [this](FState& State)
			{
				return ServerGuest.IsValid() && ServerGuest->IsDead() && ServerGuest->GetReviveSpot()->IsInteractionEnabled();
			}, EvacReviveNetworkTests::FallSeconds)
			.UntilGuest(TEXT("The guest is down on its machine"), [this](FState& State)
			{
				const AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
				return IsValid(Guest) && Guest->IsDead();
			});
	}

	/** The guest gets up on both machines, as after a revive. */
	void RaiseGuest()
	{
		Network
			.ThenServer(TEXT("The guest gets help"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(ServerGuest.IsValid(), TEXT("The guest's survivor is gone")));
				ServerGuest->Revive(/*HealthShare=*/ 0.5f, /*bGetUp=*/ true);
			})
			.UntilGuest(TEXT("The guest gets up on its machine"), [this](FState& State)
			{
				const AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
				return IsValid(Guest) && Guest->IsGettingUp();
			});
	}

	bool IsGuestUpOnGuest(const FState& State) const
	{
		const AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
		return IsValid(Guest) && !Guest->IsDead();
	}

	/** The host stands within reach of the body and holds the button. From there the game walks them to its side. */
	void StartLift()
	{
		ASSERT_THAT(IsTrue(ServerGuest.IsValid() && ServerHost.IsValid(), TEXT("A survivor is gone")));
		UEvacInteractableComponent* Spot = ServerGuest->GetReviveSpot();
		const FVector SpotLocation = Spot->GetComponentLocation();
		const FVector HostLocation(SpotLocation.X - EvacReviveNetworkTests::LiftDistance, SpotLocation.Y,
			ServerHost->GetActorLocation().Z);
		ServerHost->TeleportTo(HostLocation, FRotator::ZeroRotator, /*bIsATest=*/ false, /*bNoCheck=*/ true);
		ASSERT_THAT(IsTrue(Spot->CanBeUsedBy(ServerHost.Get()), TEXT("The host cannot lift from here")));
		ServerHost->GetInteraction()->StartInteractWith(Spot);
	}

	/** The revive gives exactly that share. From then on the survivor regenerates health again. */
	void CheckLiftedHealth()
	{
		const UEvacHealthSet* Health = ServerGuest->GetHealthSet();
		const UEvacSurvivorDefinition* Survivor = ServerGuest->GetSurvivor();
		ASSERT_THAT(IsNotNull(Survivor, TEXT("The guest plays nobody")));
		const float Given = Health->GetMaxHealth() * Survivor->ReviveHealthShare;
		constexpr float PercentToShare = 0.01f;
		const float Healed = Health->GetMaxHealth() * Survivor->HealthRegenPercent * PercentToShare * EvacReviveNetworkTests::HealedSeconds;
		const bool bShare = Health->GetHealth() >= Given - HealthTolerance
			&& Health->GetHealth() <= Given + Healed + HealthTolerance;
		ASSERT_THAT(IsTrue(bShare, FString::Printf(TEXT("Health %.1f, the lift gives %.1f"), Health->GetHealth(), Given)));
		ASSERT_THAT(IsTrue(Given + Healed < Health->GetMaxHealth(), TEXT("A share so near to full health would prove nothing")));
	}

	void LetGo(const FState& State)
	{
		ASSERT_THAT(IsTrue(ServerHost.IsValid(), TEXT("The host's survivor is gone")));
		ServerHost->GetInteraction()->StopInteract();
		LetGoTime = State.World->GetTimeSeconds();
	}

	void CheckNotLifted()
	{
		ASSERT_THAT(IsTrue(ServerGuest.IsValid(), TEXT("The guest's survivor is gone")));
		ASSERT_THAT(IsFalse(bLiftedAnyway, TEXT("The guest was lifted after the host let go")));
		ASSERT_THAT(IsNull(ServerGuest->GetReviveSpot()->GetCurrentUser(), TEXT("The spot is still taken")));
	}

	/** Polled. Also checks that the guest stays down the whole time. */
	bool HasHoldPassed(const FState& State)
	{
		if (!ServerGuest.IsValid() || !ServerHost.IsValid())
		{
			return true;
		}
		bLiftedAnyway |= !ServerGuest->IsDead();
		const double HoldTime = ServerGuest->GetReviveSpot()->GetHoldTimeFor(ServerHost.Get());
		return State.World->GetTimeSeconds() > LetGoTime + HoldTime + EvacReviveNetworkTests::AfterHoldSeconds;
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
