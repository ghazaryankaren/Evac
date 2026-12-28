#include "Settings/EvacMapSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEvacMapSettingsTest, "Evac.Menu.Maps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FEvacMapSettingsTest::RunTest(const FString& Parameters)
{
	// The game's own map needs the asset packs, which these tests do without: the network test WaveBudget plays on it.
	for (const FString& Map : { UEvacMapSettings::GetMainMenuMap(), UEvacMapSettings::GetLobbyMap() })
	{
		TestTrue(FString::Printf(TEXT("the settings name a map that exists: '%s'"), *Map), FPackageName::DoesPackageExist(Map));
	}
	return true;
}

#endif
