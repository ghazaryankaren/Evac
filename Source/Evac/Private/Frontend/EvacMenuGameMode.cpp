#include "Frontend/EvacMenuGameMode.h"

#include "EvacPlayerState.h"
#include "Frontend/EvacFrontendHUD.h"

AEvacMenuGameMode::AEvacMenuGameMode()
{
	DefaultPawnClass = nullptr;
	HUDClass = AEvacFrontendHUD::StaticClass();
	PlayerStateClass = AEvacPlayerState::StaticClass();
}
