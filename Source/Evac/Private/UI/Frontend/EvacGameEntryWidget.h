#pragma once

#include "CoreMinimal.h"
#include "UI/Common/EvacButtonWidget.h"
#include "EvacGameEntryWidget.generated.h"

class UImage;
class UTextBlock;

/** A game found on the local network, as a row of the join screen. */
UCLASS()
class UEvacGameEntryWidget : public UEvacButtonWidget
{
	GENERATED_BODY()

public:
	void SetGame(const FString& HostName, const int32 PingMs);

private:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> HostNameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PingText;

	/** Four bars, short to tall. The faster the connection, the more of them are lit. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> PingBar0;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> PingBar1;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> PingBar2;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> PingBar3;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor BarLitColor = FLinearColor(0.879f, 0.855f, 0.807f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor BarOffColor = FLinearColor(0.0331f, 0.0382f, 0.0467f, 1.f);
};
