#pragma once

#include "CoreMinimal.h"
#include "UI/Common/EvacButtonWidget.h"
#include "EvacSurvivorCardWidget.generated.h"

class UImage;
class UTextBlock;
class UTexture2D;
class UWidget;

/** A survivor's card in the lobby. A button, because pressing it picks the survivor. The lobby screen decides everything. */
UCLASS()
class UEvacSurvivorCardWidget : public UEvacButtonWidget
{
	GENERATED_BODY()

public:
	struct FHolder
	{
		/** Held by this screen's player. */
		bool bMine = false;

		bool bReady = false;

		/** Held by nobody: a bot plays the survivor. */
		bool bFree = false;

		bool bHost = false;
	};

	/** Player is the line below the name that says who plays the survivor. A null Face keeps the current portrait. */
	void SetCard(const FText& SurvivorName, const FText& Player, const FHolder& Holder, UTexture2D* Face = nullptr);

private:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PlayerText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Portrait;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> TagYou;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> TagReady;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> TagBot;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> TagHost;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> OwnMark;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor PlayerColor = FLinearColor(0.324f, 0.305f, 0.275f, 1.f);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor PlayerOwnColor = FLinearColor(0.879f, 0.855f, 0.807f, 1.f);
};
