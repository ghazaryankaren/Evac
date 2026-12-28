#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"
#include "EvacKeyCapLook.generated.h"

class UImage;
class UTextBlock;
struct FKey;

/** The look of a key cap, kept to restore it after a gamepad face button, which is drawn as a circle in the same widgets. */
USTRUCT()
struct FEvacKeyCapLook
{
	GENERATED_BODY()

	/** Returns whether the key is A, B, X or Y on a gamepad, or the button in its place on a PlayStation one. */
	static bool IsFaceButton(const FKey& Key);

	/** Draws a gamepad face button as a circle of its color, any other key as a cap, with KeyName on it. */
	void Draw(UImage* Plate, UTextBlock* Text, const FKey& Key, const FText& KeyName) const;

	UPROPERTY()
	FSlateBrush Brush;

	UPROPERTY()
	FLinearColor Color = FLinearColor::White;

	UPROPERTY()
	FSlateColor TextColor;
};
