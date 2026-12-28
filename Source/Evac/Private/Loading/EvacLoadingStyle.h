#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "EvacLoadingStyle.generated.h"

class UFont;
class UStringTable;

/** Colors, font, texts and pictures of the loading screen. Sizes are in layout units. */
USTRUCT()
struct FEvacLoadingStyle
{
	GENERATED_BODY()

	/** Loads the font, the texts and the pictures synchronously. A missing picture leaves its place empty. */
	void Load();

	/** Returns the screen's font in this typeface, or the default font if it did not load. Spacing is in thousandths of the size. */
	FSlateFontInfo MakeFont(const TCHAR* Face, const float Points, const int32 Spacing = 0) const;

	/** Returns a picture by its name in Load, or null if there is none. It lives as long as the style. */
	const FSlateBrush* FindPicture(const FName Name) const;

	/** Background, text, places not reached yet, the key and the progress line, places already reached. */
	static const FLinearColor Ink;
	static const FLinearColor Ivory;
	static const FLinearColor Gray;
	static const FLinearColor Ember;
	static const FLinearColor Amber;

	/** The size the screen is designed for. */
	static constexpr float DesignWidth = 1920.f;
	static constexpr float DesignHeight = 1080.f;

private:
	UPROPERTY(Transient)
	TObjectPtr<UFont> Font;

	/** Loaded before the first text is shown: otherwise the engine loads it in the background and shows "missing entry" meanwhile. */
	UPROPERTY(Transient)
	TObjectPtr<UStringTable> Texts;

	UPROPERTY(Transient)
	TMap<FName, FSlateBrush> Brushes;
};
