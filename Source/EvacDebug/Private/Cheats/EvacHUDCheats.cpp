#include "Cheats/EvacHUDCheats.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Engine/Texture2D.h"
#include "EvacDebug.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "UI/Common/EvacRootLayoutWidget.h"
#include "UI/Game/EvacHUD.h"
#include "UI/Game/EvacResultsColumns.h"

namespace EvacHUDCheats
{
	static UTexture2D* LoadPortrait(const TCHAR* Path)
	{
		return Cast<UTexture2D>(FSoftObjectPath(Path).TryLoad());
	}
}

void UEvacHUDCheats::EvacShowHUD(bool bShow)
{
	// Slate units, past the edge of any screen.
	constexpr double OffScreen = 100000.0;
	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(GetPlayerController(), Widgets, UUserWidget::StaticClass(), /*TopLevelOnly=*/true);
	int32 Changed = 0;
	for (UUserWidget* Widget : Widgets)
	{
		if (Widget->IsA<UEvacRootLayoutWidget>())
		{
			continue;
		}
		// Not opacity, because a brush's outline ignores it, and not visibility, because the game uses that itself to hide the
		// HUD when the match ends.
		Widget->SetRenderTranslation(FVector2D(bShow ? 0.0 : OffScreen, 0.0));
		++Changed;
	}
	if (Changed == 0)
	{
		UE_LOG(LogEvacDebug, Warning, TEXT("EvacShowHUD does nothing: %s has no HUD yet"), *GetNameSafe(GetPlayerController()));
		return;
	}
	UE_LOG(LogEvacDebug, Log, TEXT("Cheats: HUD shown %d, %d widgets"), bShow ? 1 : 0, Changed);
}

void UEvacHUDCheats::EvacPauseMenu()
{
	if (AEvacHUD* HUD = FindHUD(TEXT("EvacPauseMenu")))
	{
		HUD->TogglePauseMenu();
	}
}

void UEvacHUDCheats::EvacInventory()
{
	if (AEvacHUD* HUD = FindHUD(TEXT("EvacInventory")))
	{
		HUD->ToggleInventory();
	}
}

void UEvacHUDCheats::EvacPauseSettings()
{
	if (AEvacHUD* HUD = FindHUD(TEXT("EvacPauseSettings")))
	{
		HUD->OpenSettings();
	}
}

void UEvacHUDCheats::EvacFakeResults(bool bWithBot)
{
	AEvacHUD* HUD = FindHUD(TEXT("EvacFakeResults"));
	if (!IsValid(HUD))
	{
		return;
	}
	TArray<FEvacResultsColumn> Columns;
	Columns.SetNum(2);
	FEvacResultsColumn& Own = Columns[0];
	const APlayerState* PlayerState = GetPlayerController()->PlayerState;
	Own.SurvivorName = INVTEXT("Sarah");
	Own.PlayerName = FText::FromString(IsValid(PlayerState) ? PlayerState->GetPlayerName() : FString(TEXT("Survivor")));
	Own.bOwn = true;
	Own.Kills = 12;
	Own.Lifts = 2;
	Own.Falls = 1;
	Own.Accuracy = 64;
	Own.Portrait = EvacHUDCheats::LoadPortrait(TEXT("/Game/Evac/UI/Textures/T_UI_Portrait_Sarah.T_UI_Portrait_Sarah"));
	FEvacResultsColumn& Other = Columns[1];
	Other.SurvivorName = INVTEXT("Aaron");
	Other.bBot = bWithBot;
	Other.PlayerName = bWithBot ? FText::GetEmpty() : INVTEXT("Mike");
	Other.Kills = 9;
	Other.Lifts = 1;
	Other.Falls = 2;
	Other.Accuracy = 78;
	Other.Portrait = EvacHUDCheats::LoadPortrait(TEXT("/Game/Evac/UI/Textures/T_UI_Portrait_Aaron.T_UI_Portrait_Aaron"));
	constexpr int32 Seconds = 4 * 60 + 12;
	HUD->PresentResults(Columns, Seconds);
}

AEvacHUD* UEvacHUDCheats::FindHUD(const TCHAR* Command) const
{
	AEvacHUD* HUD = AEvacHUD::Get(GetPlayerController());
	if (!IsValid(HUD))
	{
		UE_LOG(LogEvacDebug, Warning, TEXT("%s does nothing: %s has no HUD of the game"), Command, *GetNameSafe(GetPlayerController()));
	}
	return HUD;
}
