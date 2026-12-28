#include "EvacWorldHelpers.h"

#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"

namespace UE::Evac
{
	double GetServerTime(const UWorld* World)
	{
		if (!IsValid(World))
		{
			return 0.0;
		}
		const AGameStateBase* GameState = World->GetGameState();
		return IsValid(GameState) ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
	}

	bool IsNews(const UWorld* World, const double ServerTime, const double MaxAge)
	{
		// Until the game state arrives, the time here is far behind the server's, and what is old seems to come from the future.
		return FMath::Abs(GetServerTime(World) - ServerTime) <= MaxAge;
	}

	void BlendViewTo(APlayerController* PlayerController, AActor* Target, const float BlendTime)
	{
		if (!IsValid(PlayerController) || !IsValid(Target))
		{
			return;
		}
		FViewTargetTransitionParams Blend;
		Blend.BlendTime = BlendTime;
		PlayerController->SetViewTarget(Target, Blend);
		if (!PlayerController->IsLocalController())
		{
			PlayerController->ClientSetViewTarget(Target, Blend);
		}
	}
}
