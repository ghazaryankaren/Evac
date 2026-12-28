#include "Engine/EngineBaseTypes.h"
#include "HAL/IConsoleManager.h"
#include "Loading/EvacLoadingReadiness.h"
#include "Misc/AutomationTest.h"
#include "Online/EvacSessionSubsystem.h"
#include "Scalability.h"
#include "Settings/EvacOptions.h"
#include "Settings/EvacUserSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace EvacMenuRulesTests
{
	/** In percent, 0 while the engine picks it. */
	static float GetRenderScale(const UEvacUserSettings* Settings)
	{
		float Share = 0.f;
		float Value = 0.f;
		float Min = 0.f;
		float Max = 0.f;
		Settings->GetResolutionScaleInformationEx(Share, Value, Min, Max);
		return Value;
	}

	/** What the renderer reads, in percent. */
	static float GetAppliedRenderScale()
	{
		const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
		return Variable != nullptr ? Variable->GetFloat() : -1.f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacPlayerNameTest, "Evac.Menu.PlayerName",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacPlayerNameTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("A plain name stays"), UEvacUserSettings::CleanPlayerName(TEXT("Max")), FString(TEXT("Max")));
	TestEqual(TEXT("What separates URL options goes"), UEvacUserSettings::CleanPlayerName(TEXT(" M?a=x#1 ")), FString(TEXT("Max1")));
	TestEqual(TEXT("A long name is cut, with no space left at its end"),
		UEvacUserSettings::CleanPlayerName(TEXT("Fifteen letters and more")), FString(TEXT("Fifteen letters")));
	TestTrue(TEXT("Nothing but separators is no name"), UEvacUserSettings::CleanPlayerName(TEXT(" ?=# ")).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacJoinAddressTest, "Evac.Menu.JoinAddress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacJoinAddressTest::RunTest(const FString& Parameters)
{
	struct FJoinable
	{
		const TCHAR* Typed = nullptr;
		const TCHAR* Host = nullptr;
		int32 Port = 0;
	};
	const FJoinable Joinable[] = {
		{ TEXT("192.168.1.20"), TEXT("192.168.1.20"), 7777 },
		{ TEXT("  192.168.1.20:7778 "), TEXT("192.168.1.20"), 7778 },
		// Computer names. On its own, the engine would take them for maps, and "localhost:7778" for a protocol.
		{ TEXT("DESKTOP-ABC"), TEXT("DESKTOP-ABC"), 7777 },
		{ TEXT("localhost"), TEXT("localhost"), 7777 },
		{ TEXT("localhost:7778"), TEXT("localhost"), 7778 },
		{ TEXT("[::1]:7778"), TEXT("::1"), 7778 }
	};
	for (const FJoinable& Each : Joinable)
	{
		// Parse it the same way as the engine does when it travels.
		const FString Text = UEvacSessionSubsystem::GetJoinUrl(Each.Typed);
		const FURL Url(/*Base=*/ nullptr, *Text, TRAVEL_Absolute);
		TestTrue(FString::Printf(TEXT("'%s' is an address"), Each.Typed), !Text.IsEmpty() && Url.Valid && !Url.IsLocalInternal());
		TestEqual(FString::Printf(TEXT("the host of '%s'"), Each.Typed), Url.Host, FString(Each.Host));
		TestEqual(FString::Printf(TEXT("the port of '%s'"), Each.Typed), Url.Port, Each.Port);
	}
	const TCHAR* const Refused[] = {
		TEXT(""), TEXT("   "), TEXT("192,168,0,10"), TEXT("192.168.1.20 7777"), TEXT(":7777"), TEXT("192.168.1.20:0"),
		TEXT("192.168.1.20:70000"), TEXT("/Game/Evac/Maps/L_Evac"), TEXT("192.168.1.20?listen"), TEXT("http://192.168.1.20")
	};
	for (const TCHAR* Typed : Refused)
	{
		TestTrue(FString::Printf(TEXT("'%s' is no address"), Typed), UEvacSessionSubsystem::GetJoinUrl(Typed).IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacMuteTest, "Evac.Menu.Mute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacMuteTest::RunTest(const FString& Parameters)
{
	// A separate object that is never saved, so the settings of whoever runs the test stay unchanged.
	UEvacUserSettings* Settings = NewObject<UEvacUserSettings>();
	Settings->SetToDefaults();
	Settings->SetMasterVolume(0.7f);
	Settings->SetMuted(true);
	TestEqual(TEXT("a mute is silent"), Settings->GetMasterVolume(), 0.f);
	Settings->SetMuted(false);
	TestEqual(TEXT("and gives the volume back"), Settings->GetMasterVolume(), 0.7f);

	Settings->SetMuted(true);
	Settings->SetMasterVolume(0.f);
	Settings->SetMuted(false);
	TestEqual(TEXT("a muted slider left at nothing does not forget the volume"), Settings->GetMasterVolume(), 0.7f);

	Settings->SetMuted(true);
	Settings->SetMasterVolume(0.3f);
	TestEqual(TEXT("the slider ends the mute"), Settings->GetMasterVolume(), 0.3f);

	// An old settings file without bMuted looks like this if the player had turned the sound off: only the volume is 0.
	Settings->SetMasterVolume(0.f);
	TestEqual(TEXT("a volume of 0 is silent without a mute"), Settings->GetMasterVolume(), 0.f);
	Settings->SetMuted(false);
	TestTrue(TEXT("the sound switched on is heard"), Settings->GetMasterVolume() > 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacVideoTrialTest, "Evac.Menu.VideoTrial",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacVideoTrialTest::RunTest(const FString& Parameters)
{
	const FIntPoint Before(1280, 720);
	const FIntPoint Trial(1600, 900);
	UEvacUserSettings* Settings = NewObject<UEvacUserSettings>();
	Settings->SetFullscreenMode(EWindowMode::Windowed);
	Settings->SetScreenResolution(Before);

	Settings->TryVideoMode(EWindowMode::WindowedFullscreen, Trial);
	TestEqual(TEXT("a save during the trial writes the resolution before it"), Settings->GetScreenResolution(), Before);
	TestTrue(TEXT("and the window mode"), Settings->GetFullscreenMode() == EWindowMode::Windowed);

	// The engine does this to a window that has just been resized.
	Settings->SetScreenResolution(Trial);
	Settings->ConfirmVideoMode();
	TestEqual(TEXT("the engine does not confirm the trial"), Settings->GetScreenResolution(), Before);
	Settings->UndoVideoMode();
	TestEqual(TEXT("an undo returns to the resolution before the trial"), Settings->GetScreenResolution(), Before);

	Settings->TryVideoMode(EWindowMode::WindowedFullscreen, Trial);
	Settings->KeepVideoMode();
	TestEqual(TEXT("a mode that was kept is in the settings"), Settings->GetScreenResolution(), Trial);
	TestTrue(TEXT("with its window mode"), Settings->GetFullscreenMode() == EWindowMode::WindowedFullscreen);
	Settings->ConfirmVideoMode();
	TestEqual(TEXT("and stays there"), Settings->GetLastConfirmedScreenResolution(), Trial);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacRenderScaleTest, "Evac.Menu.RenderScale",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacRenderScaleTest::RunTest(const FString& Parameters)
{
	constexpr int32 Epic = 3;
	constexpr int32 High = 2;
	constexpr float Chosen = 67.f;
	UEvacUserSettings* Settings = NewObject<UEvacUserSettings>();
	Settings->SetToDefaults();
	const float Auto = EvacMenuRulesTests::GetRenderScale(Settings);
	TestEqual(TEXT("the engine picks the render scale by default"), Auto, 0.f);
	Settings->SetOverallScalabilityLevel(High);
	Settings->SetOverallScalabilityLevel(Epic);
	TestEqual(TEXT("and goes on picking it after steps of the overall quality"),
		EvacMenuRulesTests::GetRenderScale(Settings), Auto);

	Settings->SetResolutionScaleValueEx(Chosen);
	Settings->SetOverallScalabilityLevel(High);
	TestEqual(TEXT("a scale that the player has chosen stays too"), EvacMenuRulesTests::GetRenderScale(Settings), Chosen);

	const Scalability::FQualityLevels LevelsBefore = Scalability::GetQualityLevels();
	Settings->ApplyNonResolutionSettings();
	TestEqual(TEXT("the game renders at the chosen scale"), EvacMenuRulesTests::GetAppliedRenderScale(), Chosen);
	Settings->SetResolutionScaleValueEx(Auto);
	Settings->ApplyNonResolutionSettings();
	TestEqual(TEXT("and leaves it to the engine again"), EvacMenuRulesTests::GetAppliedRenderScale(), Auto);
	Scalability::SetQualityLevels(LevelsBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacOptionStepTest, "Evac.UI.OptionStep",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacOptionStepTest::RunTest(const FString& Parameters)
{
	const int32 Values[] = { 0, 30, 60, 120 };
	TestEqual(TEXT("The next one"), FEvacOptions::GetNextOf(Values, 30, 1), 60);
	TestEqual(TEXT("The one before"), FEvacOptions::GetNextOf(Values, 30, -1), 0);
	TestEqual(TEXT("Round the end"), FEvacOptions::GetNextOf(Values, 120, 1), 0);
	TestEqual(TEXT("Round the start"), FEvacOptions::GetNextOf(Values, 0, -1), 120);
	TestEqual(TEXT("From between two, up"), FEvacOptions::GetNextOf(Values, 45, 1), 60);
	TestEqual(TEXT("From between two, down"), FEvacOptions::GetNextOf(Values, 45, -1), 30);
	TestEqual(TEXT("From past the last, up, to the first"), FEvacOptions::GetNextOf(Values, 500, 1), 0);
	TestEqual(TEXT("No step, no change"), FEvacOptions::GetNextOf(Values, 45, 0), 45);

	// The lighting options start at medium, because low turns Lumen off and washes the levels out.
	const TConstArrayView<int32> Lighting = FEvacOptions::GetLevelsOf(EEvacOption::Lighting);
	TestEqual(TEXT("The lighting's lowest step is medium"), Lighting.IsEmpty() ? -1 : Lighting[0], 1);
	TestEqual(TEXT("Down from medium the lighting goes round to epic, not to low"), FEvacOptions::GetNextOf(Lighting, 1, -1), 3);
	TestEqual(TEXT("A low lighting from an older file steps up to medium"), FEvacOptions::GetNextOf(Lighting, 0, 1), 1);
	TestEqual(TEXT("The shadows still have their low"), FEvacOptions::GetLevelsOf(EEvacOption::Shadows)[0], 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacLoadingStayTest, "Evac.Menu.LoadingStay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FEvacLoadingStayTest::RunTest(const FString& Parameters)
{
	// Time since the map loaded, far below the longest wait, s.
	constexpr float Soon = 1.f;
	for (const bool bGameMap : { false, true })
	{
		const float Settled = FEvacLoadingReadiness::GetSettleTime(bGameMap);
		TestTrue(TEXT("it stays while something is missing"),
			FEvacLoadingReadiness::ShouldStay({ .Waited = Soon, .bGameMap = bGameMap }));
		TestTrue(TEXT("and until everything has settled"),
			FEvacLoadingReadiness::ShouldStay({ .ReadyFor = 0.5f * Settled, .Waited = Soon, .bGameMap = bGameMap }));
		TestFalse(TEXT("then it goes"),
			FEvacLoadingReadiness::ShouldStay({ .ReadyFor = Settled, .Waited = Soon, .bGameMap = bGameMap }));
		TestFalse(TEXT("and it goes after the longest wait, whatever is missing"),
			FEvacLoadingReadiness::ShouldStay({ .Waited = FEvacLoadingReadiness::MaxWait, .bGameMap = bGameMap }));
		constexpr float LongCompile = 2.f * FEvacLoadingReadiness::MaxWait;
		TestTrue(TEXT("the pipeline states of the first launch have a longer wait of their own"),
			FEvacLoadingReadiness::ShouldStay({ .Waited = Soon, .CompiledFor = LongCompile, .bGameMap = bGameMap }));
		constexpr float LongestCompile = FEvacLoadingReadiness::MaxCompileWait;
		TestFalse(TEXT("which has an end too"),
			FEvacLoadingReadiness::ShouldStay({ .Waited = Soon, .CompiledFor = LongestCompile, .bGameMap = bGameMap }));
		TestFalse(TEXT("one that fades does not stop halfway"),
			FEvacLoadingReadiness::ShouldStay({ .Waited = Soon, .bFading = true, .bGameMap = bGameMap }));
	}
	return true;
}

#endif
