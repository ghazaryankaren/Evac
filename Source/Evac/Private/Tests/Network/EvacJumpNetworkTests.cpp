#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "AbilitySystemComponent.h"
#include "Characters/EvacInputDefinition.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacCombatTypes.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "EvacGameplayTags.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputActionValue.h"
#include "UObject/StrongObjectPtr.h"

/** A swing and a roll are played on the ground, so the jump button does nothing during them. */
TEST_CLASS_WITH_BASE_AND_FLAGS(Jump, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	TStrongObjectPtr<UEvacWeaponDefinition> Wrench;

	bool bLeftGround = false;

	BEFORE_EACH()
	{
		TEvacNetworkTest::Setup();
		Wrench.Reset(LoadObject<UEvacWeaponDefinition>(nullptr, TEXT("/Game/Evac/Equipment/DA_Weapon_PipeWrench.DA_Weapon_PipeWrench")));
		ASSERT_THAT(IsNotNull(Wrench.Get()));
	}

	TEST_METHOD(NoJumpDuringSwing)
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("The host takes a wrench"), [this](FState& State)
			{
				ServerHost->GetEquipment()->ArmWith(Wrench.Get());
			})
			.UntilServer(TEXT("It is out"), [this](FState& State)
			{
				return HasSettled(State, IsOnGround() && ServerHost->GetEquipment()->IsArmedWith(EEvacWeaponSlot::Melee));
			})
			.ThenServer(TEXT("The jump button"), [this](FState& State)
			{
				Press(State, &UEvacInputDefinition::JumpAction);
			})
			.UntilServer(TEXT("The host jumps"), [this](FState& State)
			{
				return ServerHost.IsValid() && !IsOnGround();
			})
			.UntilServer(TEXT("And lands"), [this](FState& State)
			{
				return HasSettled(State, IsOnGround());
			})
			.ThenServer(TEXT("The jump button right after the swing has begun"), [this](FState& State)
			{
				Swing();
				Press(State, &UEvacInputDefinition::JumpAction);
			});
		StayOnGroundDuring(UE::Evac::GameplayTags::State_Attacking);
	}

	TEST_METHOD(NoJumpDuringRoll)
	{
		FindSurvivors();
		Network
			.UntilServer(TEXT("The host stands"), [this](FState& State)
			{
				return HasSettled(State, IsOnGround());
			})
			.ThenServer(TEXT("The roll button"), [this](FState& State)
			{
				Press(State, &UEvacInputDefinition::DodgeAction);
			})
			.UntilServer(TEXT("The host rolls"), [this](FState& State)
			{
				return Has(UE::Evac::GameplayTags::State_Dodging);
			})
			.ThenServer(TEXT("The jump button"), [this](FState& State)
			{
				Press(State, &UEvacInputDefinition::JumpAction);
			});
		StayOnGroundDuring(UE::Evac::GameplayTags::State_Dodging);
	}

	void StayOnGroundDuring(const FGameplayTag Action)
	{
		Network
			.UntilServer(TEXT("The action ends"), [this, Action](FState& State)
			{
				bLeftGround |= !IsOnGround();
				return HasSettled(State, !Has(Action));
			})
			.ThenServer(TEXT("The host has stayed on the ground"), [this](FState& State)
			{
				ASSERT_THAT(IsFalse(bLeftGround, TEXT("The host has jumped")));
			});
	}

	void Swing()
	{
		ServerHost->GetAbilitySystemComponent()->AbilityLocalInputPressed(static_cast<int32>(EEvacAbilityInputID::Attack));
		ASSERT_THAT(IsTrue(Has(UE::Evac::GameplayTags::State_Attacking), TEXT("The host does not swing")));
	}

	/** For one frame, on the host's machine. */
	void Press(const FState& State, const TObjectPtr<UInputAction> UEvacInputDefinition::* Action)
	{
		const APlayerController* Player = State.World->GetFirstPlayerController();
		const UEvacInputDefinition* Actions = ServerHost->GetInputDefinition();
		UEnhancedInputLocalPlayerSubsystem* Input =
			IsValid(Player) ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Player->GetLocalPlayer()) : nullptr;
		ASSERT_THAT(IsTrue(IsValid(Input) && IsValid(Actions), TEXT("The host has no input")));
		Input->InjectInputForAction(Actions->*Action, FInputActionValue(true), {}, {});
	}

	bool IsOnGround() const
	{
		return ServerHost.IsValid() && ServerHost->GetCharacterMovement()->IsMovingOnGround();
	}

	bool Has(const FGameplayTag Action) const
	{
		return ServerHost.IsValid() && ServerHost->GetAbilitySystemComponent()->HasMatchingGameplayTag(Action);
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
