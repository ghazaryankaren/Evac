#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Common/EvacKeyCapLook.h"
#include "EvacInteractionPromptWidget.generated.h"

class UEvacInteractionViewModel;
class UImage;
class UTextBlock;
class UWidget;

/**
 * The interaction prompt. It only reads the view model. The prompt stays at the bottom of the screen, and only PointMark goes over
 * the object.
 */
UCLASS()
class UEvacInteractionPromptWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Returns the height of the prompt's top above the bottom of the screen, in layout units. 0 while the prompt is hidden. */
	float GetTopFromBottom() const;

	/** Sets the model and shows it right away. Null hides the prompt. */
	void SetViewModel(UEvacInteractionViewModel* InViewModel);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void Unbind();
	void OnSettingChanged();

	/** Hides the prompt when there is nothing to show. */
	void RefreshAll();

	/** Moves the mark. Separate, because its position changes whenever the camera turns. Needs a view model. */
	void RefreshPoint();

	/** Shows the hold progress. Separate, because it changes on every frame of a hold. Needs a view model. */
	void RefreshProgress();

	/** Shows the fuel level. Separate from the rest, because it changes every frame while refueling. Needs a view model. */
	void RefreshFuel();

	/** Needs a view model. */
	void RefreshDesigned();

	/** The plate under the key of a hold. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> KeyIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> KeyText;

	/** The key of a hold, with its ring. A single press uses PressBox instead, because there is no ring to fill. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> HoldBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PressBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> PressKeyPlate;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PressKeyText;

	/** The ring around the key, an image with the material M_UI_Ring. Its Percent is the hold progress. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> HoldRing;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ActionText;

	/** A refusal or a note above the prompt, such as that the vehicle has no fuel. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> RefuseBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> RefuseText;

	/** The mark over the object itself. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PointMark;

	/** The key with the action. Collapsed if there is only a refusal. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PromptPlate;

	/** "Hold" or "Press". While the key is held, the hold progress: "45%". */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> HoldText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> FuelBox;

	/** An image with the material M_UI_Bar. Its Percent is the fuel level. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> FuelBar;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FText HoldWord = NSLOCTEXT("EvacPrompt", "Hold", "Hold");

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FText PressWord = NSLOCTEXT("EvacPrompt", "Press", "Press");

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor KeyCapHeldColor = FLinearColor(1.f, 0.163f, 0.05f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor KeyCapColor = FLinearColor(0.879f, 0.855f, 0.807f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor KeyCapTextColor = FLinearColor(0.0070f, 0.0080f, 0.0097f, 1.f);

	UPROPERTY(Transient)
	TObjectPtr<UEvacInteractionViewModel> ViewModel;

	/** The key caps of a hold and a press. */
	UPROPERTY(Transient)
	FEvacKeyCapLook HoldCap;

	UPROPERTY(Transient)
	FEvacKeyCapLook PressCap;
};
