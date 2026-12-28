#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class SConstraintCanvas;
class SVerticalBox;
struct FEvacLoadingProgress;
struct FEvacLoadingStyle;

/**
 * What the player sees while a map loads: a picture with the progress below it and, on the way into the game, a briefing with the
 * route. It never reads game state, because during a blocking load it is drawn while the game thread is blocked.
 */
class SEvacLoadingScreen final : public SCompoundWidget
{
public:
	// clang-format off
	SLATE_BEGIN_ARGS(SEvacLoadingScreen) : _Style(nullptr), _Picture(NAME_None), _bBriefing(false)
	{
	}

		/** Must outlive the screen. */
		SLATE_ARGUMENT(const FEvacLoadingStyle*, Style)
		SLATE_ARGUMENT(FName, Picture)
		SLATE_ARGUMENT(bool, bBriefing)
		/** Never null. */
		SLATE_ARGUMENT(TSharedPtr<FEvacLoadingProgress>, Progress)
	SLATE_END_ARGS()
	// clang-format on

	void Construct(const FArguments& InArgs);

private:
	/** Adds the briefing on the left: the sector, the district, what to do there and its places. */
	void AddBriefing(const TSharedRef<SConstraintCanvas>& Canvas, const TArray<FText>& PlaceNames) const;

	TSharedRef<SVerticalBox> MakeDistrict() const;

	/** Adds the line at the bottom: the phase, the percent and the track. */
	void AddProgressLine(const TSharedRef<SConstraintCanvas>& Canvas) const;

	/** Adds "Continue" with its key below the line. Shown once there is nothing left to wait for. */
	void AddContinue(const TSharedRef<SConstraintCanvas>& Canvas) const;

	const FEvacLoadingStyle* Style = nullptr;
	bool bBriefing = false;
	TSharedPtr<FEvacLoadingProgress> Progress;
};
