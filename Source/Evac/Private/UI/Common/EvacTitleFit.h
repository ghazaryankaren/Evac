#pragma once

#include "CoreMinimal.h"
#include "Algo/AnyOf.h"

/**
 * How to fit a title that is wider than its space. The title font, Barlow Condensed, has no Cyrillic, and its fallback, Roboto,
 * is half again as wide, so a Russian title can run over its neighbors.
 */
struct FEvacTitleFit
{
	/** Returns the fit for a title that is Width wide at its original size and has this much Room. Both in the same units. */
	static FEvacTitleFit Get(const float Width, const float Room)
	{
		FEvacTitleFit Fit;
		if (Width > Room && Room > 0.f)
		{
			Fit.Size = FMath::Max(Room / Width, SmallestSize);
			Fit.Squeeze = FMath::Clamp(Room / (Width * Fit.Size), Tightest, 1.f);
		}
		return Fit;
	}

	/**
	 * Returns whether the fallback font draws some of this text. Such a title must not use the titles' negative letter spacing,
	 * because some letters extend past their own width, and it needs more line height, because the capitals are taller.
	 */
	static bool HasCyrillic(const FString& Text)
	{
		return Algo::AnyOf(Text, [](TCHAR Letter)
		{
			return Letter >= CyrillicFirst && Letter < CyrillicEnd;
		});
	}

	/** Smallest font size and smallest letter width, as fractions of the original ones. Below them a title is hard to read. */
	static constexpr float SmallestSize = 0.86f;
	static constexpr float Tightest = 0.65f;

	/** Unicode blocks Cyrillic and Cyrillic Supplement. */
	static constexpr TCHAR CyrillicFirst = 0x0400;
	static constexpr TCHAR CyrillicEnd = 0x0530;

	/** Font size as a fraction of the original one. */
	float Size = 1.f;

	/** How much to squeeze the letters after that, as a fraction of their width. */
	float Squeeze = 1.f;
};
