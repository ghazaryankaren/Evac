#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "EvacToastWidget.generated.h"

class UImage;
class UTextBlock;

/** Decides the color of a message's edge. */
enum class EEvacMessageKind : uint8
{
	News,
	Error
};

/** A message on a menu screen. It fades in and, if StaySeconds is set, goes away by itself. */
UCLASS()
class UEvacToastWidget : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	/** Replaces the previous message. An empty one hides the widget. */
	void ShowMessage(const FText& Message, const EEvacMessageKind Kind);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;

private:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MessageText;

	/** The striped edge, in ErrorColor or NewsColor. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Stripe;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor ErrorColor = FLinearColor(0.807f, 0.0368f, 0.0273f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor NewsColor = FLinearColor(1.f, 0.147f, 0.0103f, 1.f);

	/** How long the message stays, s. 0 keeps it until the next one. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look", meta = (ClampMin = "0", Units = "s"))
	float StaySeconds = 0.f;

	/** Offset from its position that the message slides in from and out to. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FVector2D ComesFrom = FVector2D(-12.0, 0.0);

	/** Time since the message appeared, s. Negative when nothing is running. */
	float ShowTime = -1.f;
};
