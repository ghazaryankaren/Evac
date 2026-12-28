#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Game/EvacHitMarks.h"
#include "EvacHitArcsWidget.generated.h"

class AEvacSurvivorCharacter;

/**
 * The hit indicator around the crosshair. Keeps where this player was hit from and paints itself, because the arcs turn with the
 * camera every frame. FEvacHitMarks computes their angles.
 */
UCLASS()
class UEvacHitArcsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Shows where a hit on this player came from. */
	void NoteHit(const FVector& From);

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, const float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
		const bool bParentEnabled) const override;

private:
	/** Null briefly while the player changes pawns. */
	const AEvacSurvivorCharacter* GetSurvivor() const;

	/** The same arcs again do not cause a repaint. */
	void SetArcs(const TArray<FEvacHitArc>& InArcs);

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	FLinearColor ArcColor = FLinearColor(1.f, 0.07f, 0.024f, 1.f);

	/** Distance from the crosshair, in layout units of a screen 1080 pixels high. Clears the widest crosshair and the lean hints. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look", meta = (ClampMin = "20"))
	float Radius = 165.f;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look", meta = (ClampMin = "1"))
	float Thickness = 6.f;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look", meta = (ClampMin = "2", ClampMax = "90", Units = "deg"))
	float HalfSpan = 17.f;

	FEvacHitMarks Marks;

	TArray<FEvacHitArc> Arcs;
};
