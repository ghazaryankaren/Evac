#include "UI/Common/EvacInputKeysSubsystem.h"

#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "Evac.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "Settings/EvacUserSettings.h"

namespace EvacInputKeys
{
	struct FShortName
	{
		FKey Key;
		const TCHAR* Name = nullptr;

		/** Null for a keyboard key. */
		const TCHAR* PlayStationName = nullptr;
	};

	/** Returns null if the engine's name is short enough. */
	const TCHAR* FindShortName(const FKey& Key, const EEvacGamepadLabels Labels)
	{
		// The PlayStation symbols are a cross, a circle, a square and a triangle. Of the UI fonts only FF_EvacSymbols has them.
		static const FShortName Names[] = {
			{ EKeys::LeftControl, TEXT("Ctrl") },
			{ EKeys::RightControl, TEXT("Ctrl") },
			{ EKeys::LeftAlt, TEXT("Alt") },
			{ EKeys::RightAlt, TEXT("Alt") },
			{ EKeys::LeftShift, TEXT("Shift") },
			{ EKeys::RightShift, TEXT("Shift") },
			{ EKeys::Gamepad_FaceButton_Bottom, TEXT("A"), TEXT("\u2715") },
			{ EKeys::Gamepad_FaceButton_Right, TEXT("B"), TEXT("\u25CB") },
			{ EKeys::Gamepad_FaceButton_Left, TEXT("X"), TEXT("\u25A1") },
			{ EKeys::Gamepad_FaceButton_Top, TEXT("Y"), TEXT("\u25B3") },
			{ EKeys::Gamepad_LeftThumbstick, TEXT("LS"), TEXT("L3") },
			{ EKeys::Gamepad_RightThumbstick, TEXT("RS"), TEXT("R3") },
			{ EKeys::Gamepad_RightShoulder, TEXT("RB"), TEXT("R1") },
			{ EKeys::Gamepad_LeftTriggerAxis, TEXT("LT"), TEXT("L2") },
			{ EKeys::Gamepad_RightTriggerAxis, TEXT("RT"), TEXT("R2") },
			{ EKeys::Gamepad_Special_Left, TEXT("View"), TEXT("Share") },
			{ EKeys::Gamepad_Special_Right, TEXT("Menu"), TEXT("Options") },
		};
		for (const FShortName& Short : Names)
		{
			if (Short.Key == Key)
			{
				const bool bPlayStation = Labels == EEvacGamepadLabels::PlayStation && Short.PlayStationName != nullptr;
				return bPlayStation ? Short.PlayStationName : Short.Name;
			}
		}
		return nullptr;
	}
}

UEvacInputKeysSubsystem* UEvacInputKeysSubsystem::Get(const APlayerController* Player)
{
	return IsValid(Player) ? ULocalPlayer::GetSubsystem<UEvacInputKeysSubsystem>(Player->GetLocalPlayer()) : nullptr;
}

void UEvacInputKeysSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UEnhancedInputLocalPlayerSubsystem* Input = Collection.InitializeDependency<UEnhancedInputLocalPlayerSubsystem>();
	if (IsValid(Input))
	{
		// Not OnMappingContextAdded: the engine rebuilds the mappings only later in the frame.
		Input->ControlMappingsRebuiltDelegate.AddDynamic(this, &UEvacInputKeysSubsystem::OnMappingsRebuilt);
	}
	ShownLabels = GetGamepadLabels();
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get(); IsValid(Settings))
	{
		Settings->OnSettingChanged.AddUObject(this, &UEvacInputKeysSubsystem::OnSettingChanged);
	}
}

void UEvacInputKeysSubsystem::Deinitialize()
{
	if (UEvacUserSettings* Settings = UEvacUserSettings::Get(); IsValid(Settings))
	{
		Settings->OnSettingChanged.RemoveAll(this);
	}
	Super::Deinitialize();
}

void UEvacInputKeysSubsystem::OnMappingsRebuilt()
{
	TellKeysChanged();
}

void UEvacInputKeysSubsystem::OnSettingChanged()
{
	if (ShownLabels != GetGamepadLabels())
	{
		ShownLabels = GetGamepadLabels();
		TellKeysChanged();
	}
}

void UEvacInputKeysSubsystem::SetUsingGamepad(const bool bGamepad)
{
	if (bUsingGamepad != bGamepad)
	{
		bUsingGamepad = bGamepad;
		TellKeysChanged();
	}
}

void UEvacInputKeysSubsystem::TellKeysChanged()
{
	UE_LOG(LogEvac, Verbose, TEXT("Event: OnKeysChanged %s, gamepad %d"), *GetNameSafe(GetLocalPlayer()), bUsingGamepad ? 1 : 0);
	OnKeysChanged.Broadcast();
}

EEvacGamepadLabels UEvacInputKeysSubsystem::GetGamepadLabels()
{
	const UEvacUserSettings* Settings = UEvacUserSettings::Get();
	return IsValid(Settings) ? Settings->GetGamepadLabels() : EEvacGamepadLabels::Xbox;
}

FText UEvacInputKeysSubsystem::GetKeyName(const FKey& Key, const EEvacGamepadLabels Labels)
{
	if (const TCHAR* ShortName = EvacInputKeys::FindShortName(Key, Labels))
	{
		return FText::AsCultureInvariant(ShortName);
	}
	return Key.GetDisplayName(/*bLongDisplayName=*/false);
}

FKey UEvacInputKeysSubsystem::ChooseKey(const TArray<FKey>& Keys, const bool bGamepad)
{
	for (const FKey& Key : Keys)
	{
		if (Key.IsGamepadKey() == bGamepad)
		{
			return Key;
		}
	}
	return Keys.IsEmpty() ? EKeys::Invalid : Keys[0];
}

FKey UEvacInputKeysSubsystem::GetKeyFor(const UInputAction* Action) const
{
	return ChooseKey(FindKeys(Action), bUsingGamepad);
}

FText UEvacInputKeysSubsystem::GetKeyTextFor(const UInputAction* Action) const
{
	const FKey Key = GetKeyFor(Action);
	return Key.IsValid() ? GetKeyName(Key, GetGamepadLabels()) : FText::GetEmpty();
}

bool UEvacInputKeysSubsystem::IsKeyFor(const UInputAction* Action, const FKey& Key) const
{
	return FindKeys(Action).Contains(Key);
}

bool UEvacInputKeysSubsystem::IsHeld(const UInputAction* Action) const
{
	const ULocalPlayer* Local = GetLocalPlayer();
	const APlayerController* Player = IsValid(Local) ? Local->GetPlayerController(Local->GetWorld()) : nullptr;
	return IsValid(Player) && FindKeys(Action).ContainsByPredicate([Player](const FKey& Key)
	{
		return Player->IsInputKeyDown(Key);
	});
}

TArray<FKey> UEvacInputKeysSubsystem::FindKeys(const UInputAction* Action) const
{
	const UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	const bool bAnswers = IsValid(Action) && IsValid(Input);
	return bAnswers ? Input->QueryKeysMappedToAction(Action) : TArray<FKey>();
}
