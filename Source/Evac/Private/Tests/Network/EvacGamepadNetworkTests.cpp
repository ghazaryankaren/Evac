#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Slate/SceneViewport.h"
#include "Vehicle/EvacVehicle.h"
#include "Widgets/SViewport.h"

/**
 * The right stick pushed up has to look up in every mapping context. The event goes through the viewport, because the viewport
 * flips the sign of this axis before the mapping contexts see it.
 */
TEST_CLASS_WITH_BASE_AND_FLAGS(GamepadLook, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	TWeakObjectPtr<AEvacVehicle> ServerVehicle;

	/** Before the stick moved, degrees. */
	float StartPitch = 0.f;

	TEST_METHOD(StickUpLooksUpOnFoot)
	{
		FindSurvivors();
		Network.UntilGuest(TEXT("The guest is on foot"), [this](FState& State)
		{
			const AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
			return HasSettled(State, IsValid(Guest) && !Guest->IsInVehicle());
		});
		CheckStickUpLooksUp();
	}

	TEST_METHOD(StickUpLooksUpAtWheel)
	{
		FindVehicle();
		Network
			.ThenServer(TEXT("The guest gets in at the wheel"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(ServerVehicle->BoardAsDriver(ServerGuest.Get()), TEXT("The guest could not take the wheel")));
			})
			.UntilGuest(TEXT("The guest drives"), [this](FState& State)
			{
				const APlayerController* Player = State.World->GetFirstPlayerController();
				return HasSettled(State, IsValid(Player) && IsValid(Cast<AEvacVehicle>(Player->GetPawn())));
			});
		CheckStickUpLooksUp();
	}

	TEST_METHOD(StickUpLooksUpBesideDriver)
	{
		FindVehicle();
		Network
			.ThenServer(TEXT("The host at the wheel, the guest beside"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(ServerVehicle->BoardAsDriver(ServerHost.Get()), TEXT("The host could not take the wheel")));
				ASSERT_THAT(IsTrue(ServerVehicle->BoardAsPassenger(ServerGuest.Get()), TEXT("The guest could not get in")));
			})
			.UntilGuest(TEXT("The guest rides"), [this](FState& State)
			{
				const AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
				return HasSettled(State, IsValid(Guest) && Guest->IsInVehicle());
			});
		CheckStickUpLooksUp();
	}

	void FindVehicle()
	{
		FindSurvivors();
		Network
			.UntilServer(TEXT("The vehicle stands on the server"), [this](FState& State)
			{
				ServerVehicle = FindOnly<AEvacVehicle>(State);
				return StandsOnWheels(State, ServerVehicle.Get());
			})
			.ThenServer(TEXT("It moves to the open floor"), [this](FState& State)
			{
				MoveToOpenFloor(ServerVehicle.Get());
			});
	}

	void CheckStickUpLooksUp()
	{
		Network
			.ThenGuest(TEXT("Before the stick moves"), [this](FState& State)
			{
				StartPitch = GetLookPitch(State);
			})
			.UntilGuest(TEXT("The stick turns the camera"), [this](FState& State)
			{
				PushRightStickUp(State);
				return HasClearlyTurned(State);
			})
			.ThenGuest(TEXT("The camera turned up"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(GetLookPitch(State) > StartPitch, TEXT("The stick pushed up turned the camera down")));
			});
	}

	bool HasClearlyTurned(const FState& State) const
	{
		constexpr float ClearTurn = 5.f;
		return FMath::Abs(GetLookPitch(State) - StartPitch) > ClearTurn;
	}

	/** One frame of a stick held all the way up, as the device reports it: up is positive. */
	static void PushRightStickUp(const FState& State)
	{
		UGameViewportClient* Client = State.World->GetGameViewport();
		FSceneViewport* Viewport = IsValid(Client) ? Client->GetGameViewport() : nullptr;
		if (Viewport != nullptr)
		{
			const FAnalogInputEvent Up(EKeys::Gamepad_RightY, FModifierKeysState(), /*InUserIndex=*/ 0u, /*bInIsRepeat=*/ false,
				/*InCharacterCode=*/ 0, /*InKeyCode=*/ 0, /*InAnalogValue=*/ 1.f);
			Viewport->OnAnalogValueChanged(FGeometry(), Up);
		}
	}

	/** Degrees, up is positive. */
	static float GetLookPitch(const FState& State)
	{
		const APlayerController* Player = State.World->GetFirstPlayerController();
		return IsValid(Player) ? static_cast<float>(FRotator::NormalizeAxis(Player->GetControlRotation().Pitch)) : 0.f;
	}
};

/**
 * CommonUI sees every key before the game does and may turn it into another one: the A button into a mouse click. The game's
 * viewport remembers the keys that got through to it.
 */
TEST_CLASS_WITH_BASE_AND_FLAGS(GamepadButtons, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	const TArray<FKey> Buttons = { EKeys::Gamepad_RightThumbstick, EKeys::Gamepad_LeftThumbstick, EKeys::Gamepad_FaceButton_Bottom,
		EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_RightShoulder,
		EKeys::Gamepad_LeftTrigger, EKeys::Gamepad_RightTrigger, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down,
		EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right };

	TEST_METHOD(EveryButtonReachesGame)
	{
		FindSurvivors();
		Network
			.UntilGuest(TEXT("The guest is on foot"), [this](FState& State)
			{
				return HasSettled(State, IsValid(FindOwnSurvivor(State)));
			})
			.ThenGuest(TEXT("The guest's window gets the keys and the mouse"), [](FState& State)
			{
				GiveKeysAndMouseToWindow(State);
			})
			.UntilGuest(TEXT("The window has them"), [](FState& State)
			{
				return State.World->GetGameViewport()->GetGameViewportWidget()->HasMouseCapture();
			})
			.ThenGuest(TEXT("Every button gets through"), [this](FState& State)
			{
				for (const FKey& Button : Buttons)
				{
					const bool bReached = PressReachesGame(State, Button);
					ASSERT_THAT(IsTrue(bReached, FString::Printf(TEXT("%s did not reach the game"), *Button.ToString())));
				}
			});
	}

	/** Slate does it on the next frame. */
	static void GiveKeysAndMouseToWindow(const FState& State)
	{
		const TSharedPtr<SViewport> Window = State.World->GetGameViewport()->GetGameViewportWidget();
		ULocalPlayer* Player = State.World->GetFirstLocalPlayerFromController();
		Player->GetSlateOperations().SetUserFocus(Window.ToSharedRef()).CaptureMouse(Window.ToSharedRef());
	}

	/** Presses and releases the button the way the device does. */
	static bool PressReachesGame(const FState& State, const FKey& Button)
	{
		const FKeyEvent Event(Button, FModifierKeysState(), /*InUserIndex=*/ 0u, /*bInIsRepeat=*/ false, /*InCharacterCode=*/ 0,
			/*InKeyCode=*/ 0);
		FSlateApplication::Get().ProcessKeyDownEvent(Event);
		const bool bReached = State.World->GetGameViewport()->Viewport->KeyState(Button);
		FSlateApplication::Get().ProcessKeyUpEvent(Event);
		return bReached;
	}
};

#endif // ENABLE_PIE_NETWORK_TEST

#endif // WITH_EDITOR
