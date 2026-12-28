#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EvacLeanHintWidget.generated.h"

class UCanvasPanel;
class UObject;
class UOverlay;
class UTextBlock;
class UTexture2D;
class UWidget;

/** Opacity of a hint that fades in and out and does not flicker while its cause comes and goes. */
struct FEvacSoftHint
{
	/** What is wanted of the hint this frame. */
	enum class EWish : uint8
	{
		/** The hint makes no sense here anymore: start fading out right away. */
		Leave,
		/** Nothing calls for it now: keep it until StayTime is over. */
		Stay,
		Show
	};

	/** Returns the opacity, 0 once the hint is gone. */
	float Advance(const EWish Wish, const float DeltaTime);
	float GetOpacity() const
	{
		return Opacity;
	}

	static constexpr float FadeInTime = 0.15f;
	static constexpr float FadeOutTime = 0.25f;

	/** How long the hint stays after it was last wanted, s. */
	static constexpr float StayTime = 0.4f;

private:
	float Opacity = 0.f;
	float SinceWanted = StayTime;
};

/**
 * Shows a keyboard player how to lean out while aiming: "Q  Lean" to the left of the crosshair and "Lean  E" to its right. Covers
 * the whole screen but takes no clicks. The layout is built in code, and the widget blueprint only sets the look.
 */
UCLASS()
class UEvacLeanHintWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;

private:
	struct FHint
	{
		/** -1 for the left, 1 for the right. */
		int32 Side = 0;

		/** The whole hint and the name of its key. Both are owned by this widget's tree. */
		TWeakObjectPtr<UWidget> Row;
		TWeakObjectPtr<UTextBlock> Key;

		FEvacSoftHint Fade;
	};

	/** Side is -1 for the left and 1 for the right. */
	FHint MakeHint(UCanvasPanel* Root, const int32 Side);

	/** Returns the key cap. OutName receives the text block for the key's name, still empty. */
	UOverlay* MakeKey(UTextBlock*& OutName);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	TObjectPtr<UObject> Font;

	/** A rounded box if not set. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	TObjectPtr<UTexture2D> KeyCap;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor KeyCapTint = FLinearColor::White;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor KeyTextColor = FLinearColor::Black;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor TextColor = FLinearColor::White;

	TArray<FHint> Hints;
};
