#pragma once

#include "CoreMinimal.h"

class IWidgetCompilerLog;
struct FSlateBrush;
struct FSlateFontInfo;
class UObject;
class UTextBlock;
class UTexture2D;
class UWidget;

/** Every function here ignores a null widget. */
namespace UE::Evac::Widgets
{
	/** Shows the widget without letting it take clicks, or collapses it so it takes no space. */
	void ShowOrCollapse(UWidget* Widget, const bool bShow);

	/** Shows the widget without letting it take clicks, or hides it but keeps its space, so the rest does not move. */
	void ShowOrHide(UWidget* Widget, const bool bShow);

	void SetText(UTextBlock* TextBlock, const FText& Text);

	/** Sets the text only if the block shows a different one. For calls repeated every frame. */
	void SetTextIfChanged(UTextBlock* TextBlock, const FText& Text);

	FSlateBrush MakeRoundBrush(const FVector2f& Size);

	/** Returns this typeface of the font at this size, or of the default font if Font is null. */
	FSlateFontInfo MakeFont(const UObject* Font, const float Points, const FName Face);

	/** Returns how much of a frame counts for an entrance, s. A long first frame would otherwise use the entrance up. */
	float LimitEntranceStep(const float DeltaTime);

	/** Returns how far a part has come in at this fraction (0 to 1) of its entrance: fast at first, slow at the end. */
	float EaseEntrance(const float Share);

	/**
	 * Share is the elapsed fraction of the entrance: at 0 or below the part is still at the start, from 1 on it is in place. From
	 * is an offset from the part's final position.
	 */
	void ShowEntrance(UWidget* Part, const float Share, const FVector2D& From);

	/** Returns the number with at least two digits: "07". */
	FText MakeTwoDigits(const int32 Number);

#if WITH_EDITOR
	/** Adds a warning to the log of a compiling widget blueprint if one of its pictures is not set. */
	void WarnIfNotSet(IWidgetCompilerLog& CompileLog, const UTexture2D* Picture, const FName PropertyName);
#endif
}
