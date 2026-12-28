#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "Settings/EvacUserSettings.h"
#include "UI/Common/EvacInputKeysSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacKeyNamesTest, "Evac.UI.KeyNames",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEvacKeyNamesTest::RunTest(const FString& Parameters)
{
	struct FNamedKey
	{
		FKey Key;
		const TCHAR* Xbox = nullptr;
		const TCHAR* PlayStation = nullptr;
	};
	const FNamedKey NamedKeys[] = {
		{ EKeys::LeftControl, TEXT("Ctrl"), TEXT("Ctrl") },
		{ EKeys::RightShift, TEXT("Shift"), TEXT("Shift") },
		{ EKeys::LeftAlt, TEXT("Alt"), TEXT("Alt") },
		{ EKeys::E, TEXT("E"), TEXT("E") },
		{ EKeys::Gamepad_LeftThumbstick, TEXT("LS"), TEXT("L3") },
		{ EKeys::Gamepad_RightThumbstick, TEXT("RS"), TEXT("R3") },
		{ EKeys::Gamepad_RightShoulder, TEXT("RB"), TEXT("R1") },
		{ EKeys::Gamepad_RightTriggerAxis, TEXT("RT"), TEXT("R2") },
		{ EKeys::Gamepad_Special_Left, TEXT("View"), TEXT("Share") },
		// A cross, a circle, a square and a triangle.
		{ EKeys::Gamepad_FaceButton_Bottom, TEXT("A"), TEXT("\u2715") },
		{ EKeys::Gamepad_FaceButton_Right, TEXT("B"), TEXT("\u25CB") },
		{ EKeys::Gamepad_FaceButton_Left, TEXT("X"), TEXT("\u25A1") },
		{ EKeys::Gamepad_FaceButton_Top, TEXT("Y"), TEXT("\u25B3") }
	};
	for (const FNamedKey& Named : NamedKeys)
	{
		const FString Xbox = UEvacInputKeysSubsystem::GetKeyName(Named.Key, EEvacGamepadLabels::Xbox).ToString();
		TestEqual(FString::Printf(TEXT("%s with the Xbox names"), *Named.Key.ToString()), Xbox, FString(Named.Xbox));
		const FString PlayStation = UEvacInputKeysSubsystem::GetKeyName(Named.Key, EEvacGamepadLabels::PlayStation).ToString();
		TestEqual(FString::Printf(TEXT("%s with the PlayStation names"), *Named.Key.ToString()), PlayStation, FString(Named.PlayStation));
	}

	const TArray<FKey> Both = { EKeys::E, EKeys::Gamepad_FaceButton_Left, EKeys::F };
	TestTrue(TEXT("The keyboard's first key"), UEvacInputKeysSubsystem::ChooseKey(Both, /*bGamepad=*/ false) == EKeys::E);
	TestTrue(TEXT("The gamepad's button"), UEvacInputKeysSubsystem::ChooseKey(Both, /*bGamepad=*/ true) == EKeys::Gamepad_FaceButton_Left);
	TestTrue(TEXT("The other device when this one has no key"),
		UEvacInputKeysSubsystem::ChooseKey({ EKeys::Tab }, /*bGamepad=*/ true) == EKeys::Tab);
	TestFalse(TEXT("Nothing for an action without keys"),
		UEvacInputKeysSubsystem::ChooseKey(TArray<FKey>(), /*bGamepad=*/ false).IsValid());
	return true;
}

#endif
