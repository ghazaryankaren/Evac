#include "Loading/EvacLoadingReadiness.h"

#include "ContentStreaming.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "ShaderPipelineCache.h"

EEvacLoadingWait FEvacLoadingReadiness::GetWait(const UWorld* World, const bool bGameMap)
{
	if (!IsValid(World) || !World->HasBegunPlay() || !IsValid(World->GetGameInstance()))
	{
		return EEvacLoadingWait::World;
	}
	if (!World->AreAlwaysLoadedLevelsLoaded() || World->IsVisibilityRequestPending())
	{
		return EEvacLoadingWait::Levels;
	}
	const APlayerController* Player = World->GetGameInstance()->GetFirstLocalPlayerController();
	if (!IsValid(Player))
	{
		return EEvacLoadingWait::Player;
	}
	if (bGameMap && !IsValid(Player->GetPawn()))
	{
		return EEvacLoadingWait::Survivor;
	}
	// The map's components and the combat effects (UEvacPreloadSubsystem) request their pipeline states as they load, and a
	// component whose states are still compiling is not drawn. Checked before the textures, which stream in meanwhile: their time is
	// shorter and must not run out during a long compilation.
	if (FShaderPipelineCache::NumPrecompilesRemaining() > 0)
	{
		return EEvacLoadingWait::PipelineStates;
	}
	// Nobody notices this few textures still streaming in around the camera.
	constexpr int32 FewWanted = 5;
	return IStreamingManager::Get().GetNumWantingResources() > FewWanted ? EEvacLoadingWait::Textures : EEvacLoadingWait::Nothing;
}

float FEvacLoadingReadiness::GetSettleTime(const bool bGameMap)
{
	constexpr float Settle = 0.5f;
	constexpr float SettleInGame = 1.2f;
	return bGameMap ? SettleInGame : Settle;
}

bool FEvacLoadingReadiness::ShouldStay(const FMoment& Now)
{
	const bool bTimeLeft = Now.Waited < MaxWait && Now.CompiledFor < MaxCompileWait;
	return !Now.bFading && bTimeLeft && Now.ReadyFor < GetSettleTime(Now.bGameMap);
}

const TCHAR* FEvacLoadingReadiness::GetName(const EEvacLoadingWait Wait)
{
	switch (Wait)
	{
	case EEvacLoadingWait::Nothing:
		return TEXT("nothing");
	case EEvacLoadingWait::World:
		return TEXT("the world");
	case EEvacLoadingWait::Levels:
		return TEXT("the levels");
	case EEvacLoadingWait::Player:
		return TEXT("the player");
	case EEvacLoadingWait::Survivor:
		return TEXT("the survivor");
	case EEvacLoadingWait::Textures:
		return TEXT("the textures");
	case EEvacLoadingWait::PipelineStates:
		return TEXT("the pipeline states");
	default:
		return TEXT("unknown");
	}
}
