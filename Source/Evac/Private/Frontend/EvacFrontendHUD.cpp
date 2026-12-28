#include "Frontend/EvacFrontendHUD.h"

#include "Frontend/EvacLobbyPlayerController.h"
#include "Frontend/EvacMenuSceneComponent.h"
#include "GameFramework/PlayerController.h"
#include "Loading/EvacPreloadSubsystem.h"
#include "UI/Common/EvacRootLayoutWidget.h"
#include "UI/Common/EvacUISettings.h"
#include "UI/Frontend/EvacLobbyScreenWidget.h"
#include "UI/Frontend/EvacMainMenuScreenWidget.h"

AEvacFrontendHUD::AEvacFrontendHUD()
{
	Scene = CreateDefaultSubobject<UEvacMenuSceneComponent>(TEXT("Scene"));
}

AEvacFrontendHUD* AEvacFrontendHUD::Get(const AController* Player)
{
	const APlayerController* Owner = Cast<APlayerController>(Player);
	return IsValid(Owner) ? Owner->GetHUD<AEvacFrontendHUD>() : nullptr;
}

void AEvacFrontendHUD::BeginPlay()
{
	Super::BeginPlay();
	if (!IsValid(PlayerOwner))
	{
		return;
	}
	// In a world that is already playing, such as when a guest joins the lobby, the engine sets this only after BeginPlay, but
	// the first screen needs its HUD before that.
	PlayerOwner->MyHUD = this;
	Layout = UEvacRootLayoutWidget::Create(PlayerOwner);
	UEvacPreloadSubsystem::CallWhenLoaded(this, FSimpleDelegate::CreateUObject(this, &AEvacFrontendHUD::OpenFirstScreen));
}

void AEvacFrontendHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsValid(Layout))
	{
		Layout->RemoveFromParent();
	}
	Super::EndPlay(EndPlayReason);
}

void AEvacFrontendHUD::OpenFirstScreen()
{
	if (!IsValid(Layout))
	{
		return;
	}
	const UEvacUISettings* UISettings = GetDefault<UEvacUISettings>();
	if (IsValid(Cast<AEvacLobbyPlayerController>(PlayerOwner)))
	{
		Layout->Push<UEvacLobbyScreenWidget>(UEvacUISettings::Resolve(UISettings->LobbyScreen));
	}
	else
	{
		Layout->Push<UEvacMainMenuScreenWidget>(UEvacUISettings::Resolve(UISettings->MainMenuScreen));
	}
}
