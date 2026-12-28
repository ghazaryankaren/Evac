#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Common/EvacKeyCapLook.h"
#include "EvacKeyCapWidget.generated.h"

class UImage;
class UInputAction;
class UTextBlock;
class UTexture2D;
struct FKey;

/**
 * The key of an input action on the current device: a cap with the key's name, an icon, or the colored circle of a gamepad face
 * button. It follows UEvacInputKeysSubsystem by itself.
 */
UCLASS(meta = (DisableNativeTick))
class UEvacKeyCapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** A null action keeps the last key. */
	void SetAction(const UInputAction* InAction);

	/** Highlights a cap. Icons and circles keep their look. */
	void SetLit(const bool bInLit);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void OnKeysChanged();

	void Refresh();

	/** Applies the cap's colors. Does nothing while the key is an icon or a circle. */
	void RefreshCap();

	/** Returns the key's icon from KeyIcons, or null. OutAngle is how far to turn it clockwise, degrees. */
	UTexture2D* FindIcon(const FKey& InKey, float& OutAngle) const;

	/** What is behind the key's name: the cap, the icon or the circle. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> KeyPlate;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> KeyText;

	/** Keys drawn as icons, by key name (Gamepad_DPad_Left). Any other key gets a cap or a circle. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	TMap<FName, TObjectPtr<UTexture2D>> KeyIcons;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor IconColor = FLinearColor(0.879f, 0.855f, 0.807f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor LitColor = FLinearColor(1.f, 0.147f, 0.0103f, 1.f);

	UPROPERTY(Transient)
	TObjectPtr<const UInputAction> Action;

	/** The cap as it is in the widget blueprint. */
	UPROPERTY(Transient)
	FEvacKeyCapLook CapLook;

	/** The key is currently drawn as a cap. */
	bool bCap = true;

	bool bLit = false;
};
