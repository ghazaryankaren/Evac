#include "EvacDebug.h"

#include "Cheats/EvacCombatCheats.h"
#include "Cheats/EvacHUDCheats.h"
#include "Cheats/EvacMenuCheats.h"
#include "Cheats/EvacPlayerCheats.h"
#include "GameFramework/CheatManager.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogEvacDebug);

/** Hooks into the game through the engine's extension points. The game knows nothing about it. */
class FEvacDebugModule final : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		CheatManagerCreatedHandle = UCheatManager::RegisterForOnCheatManagerCreated(
			FOnCheatManagerCreated::FDelegate::CreateStatic(&FEvacDebugModule::OnCheatManagerCreated));
		UE_LOG(LogEvacDebug, Log, TEXT("EvacDebug: loaded"));
	}

	virtual void ShutdownModule() override
	{
		UCheatManager::UnregisterFromOnCheatManagerCreated(CheatManagerCreatedHandle);
	}

private:
	/** The console finds a cheat manager's commands through its extensions. */
	static void OnCheatManagerCreated(UCheatManager* CheatManager)
	{
		if (!IsValid(CheatManager))
		{
			return;
		}
		CheatManager->AddCheatManagerExtension(NewObject<UEvacCombatCheats>(CheatManager));
		CheatManager->AddCheatManagerExtension(NewObject<UEvacHUDCheats>(CheatManager));
		CheatManager->AddCheatManagerExtension(NewObject<UEvacMenuCheats>(CheatManager));
		CheatManager->AddCheatManagerExtension(NewObject<UEvacPlayerCheats>(CheatManager));
	}

	FDelegateHandle CheatManagerCreatedHandle;
};

IMPLEMENT_MODULE(FEvacDebugModule, EvacDebug);
