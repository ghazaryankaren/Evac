#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "EvacFrontendHUD.generated.h"

class AController;
class UEvacMenuSceneComponent;
class UEvacRootLayoutWidget;

/** HUD of the main menu and the lobby: the screens and the scene behind them. */
UCLASS(MinimalAPI)
class AEvacFrontendHUD final : public AHUD
{
	GENERATED_BODY()

public:
	AEvacFrontendHUD();

	/** Null during a match and for a remote player. */
	EVAC_API static AEvacFrontendHUD* Get(const AController* Player);

	/** Null until the HUD begins play. */
	UEvacRootLayoutWidget* GetLayout() const
	{
		return Layout;
	}

	UEvacMenuSceneComponent* GetScene() const
	{
		return Scene;
	}

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Opens the main menu or the lobby, once the widgets are loaded. */
	void OpenFirstScreen();

	UPROPERTY(Transient)
	TObjectPtr<UEvacRootLayoutWidget> Layout;

	/** Switches to the camera that each screen asks for. */
	UPROPERTY(VisibleAnywhere, Category = "Evac|Menu")
	TObjectPtr<UEvacMenuSceneComponent> Scene;
};
