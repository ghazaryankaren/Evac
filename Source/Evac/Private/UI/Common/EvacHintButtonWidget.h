#pragma once

#include "CoreMinimal.h"
#include "UI/Common/EvacButtonWidget.h"
#include "UI/Common/EvacKeyCapLook.h"
#include "EvacHintButtonWidget.generated.h"

class UImage;
class UTextBlock;
class UWidget;

enum class EEvacHintKey : uint8
{
	/** Enter, or the gamepad's A. */
	Accept,
	/** Esc, or the gamepad's B. */
	Back,
	/** The left and right arrows, or the D-pad. */
	LeftRight,
	/** The up and down arrows, or the D-pad. */
	UpDown,
	/** A keyboard key named by the caller. The hint is hidden with a gamepad. */
	Other
};

/**
 * One hint in a menu's bottom row: a key and what it does. A hint with an action can be clicked, but it never takes the focus, so
 * the keys and the gamepad never land on it.
 */
UCLASS()
class UEvacHintButtonWidget : public UEvacButtonWidget
{
	GENERATED_BODY()

public:
	/** InKeyName is needed only for EEvacHintKey::Other. */
	void SetHint(const EEvacHintKey InKey, const FText& Text, const FText& InKeyName = FText::GetEmpty());

	/** Call after SetHint, and again when the gamepad's buttons get other names. */
	void ShowDevice(const bool bGamepad);

protected:
	virtual void NativeOnInitialized() override;

private:
	/** The key cap. A gamepad button is drawn here as a circle, see FEvacKeyCapLook. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> KeyPlate;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> KeyText;

	/** The second key cap, only for a pair of arrows. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> SecondKey;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SecondKeyText;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor KeyCapColor = FLinearColor(0.879f, 0.855f, 0.807f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor KeyCapTextColor = FLinearColor(0.0070f, 0.0080f, 0.0097f, 1.f);

	UPROPERTY(Transient)
	FEvacKeyCapLook CapLook;

	EEvacHintKey Key = EEvacHintKey::Accept;
	FText KeyName;
};
