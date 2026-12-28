#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EvacMarkerWidget.generated.h"

class UImage;
class UTextBlock;
class UTexture2D;
class UWidget;

/** One class for every HUD marker. They differ only in looks, which their widget blueprints set. */
UCLASS()
class UEvacMarkerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/**
	 * Sets what the marker shows. The HUD positions it.
	 *
	 * @param Name Name of the target, inserted into NameFormat.
	 * @param IconName Key in IconTextures. None or an unknown name keeps the current icon.
	 */
	void SetMarker(const FText& Name, const int32 Meters, const FName IconName);

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;

private:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Column;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Ping;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Icon;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DistText;

	/** "{0}" for the objective, "{0} is down" for the teammate. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FText NameFormat = INVTEXT("{0}");

	/** Icons by name, see FEvacMarkerIcons. If empty, the icon stays as set in the widget blueprint. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	TMap<FName, TObjectPtr<UTexture2D>> IconTextures;
};
