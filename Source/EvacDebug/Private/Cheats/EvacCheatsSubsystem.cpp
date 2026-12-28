#include "Cheats/EvacCheatsSubsystem.h"

#include "Engine/LocalPlayer.h"
#include "EvacDebug.h"
#include "GameFramework/CheatManager.h"
#include "GameFramework/PlayerController.h"
#include "Stands/EvacStandSubsystem.h"

UEvacCheatsSubsystem* UEvacCheatsSubsystem::Get(const ULocalPlayer* LocalPlayer)
{
	return ULocalPlayer::GetSubsystem<UEvacCheatsSubsystem>(LocalPlayer);
}

bool UEvacCheatsSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return (GIsEditor || UEvacStandSubsystem::IsStandRun()) && Super::ShouldCreateSubsystem(Outer);
}

void UEvacCheatsSubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);
	if (IsValid(NewPlayerController) && !IsValid(NewPlayerController->CheatManager))
	{
		NewPlayerController->EnableCheats();
		UE_LOG(LogEvacDebug, Log, TEXT("Cheats: on for %s, net mode %d"), *NewPlayerController->GetName(),
			static_cast<int32>(NewPlayerController->GetNetMode()));
	}
}
