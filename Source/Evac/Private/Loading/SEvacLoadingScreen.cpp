#include "Loading/SEvacLoadingScreen.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "EvacUIText.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Loading/EvacLoadingProgress.h"
#include "Loading/EvacLoadingStyle.h"
#include "Loading/SEvacRouteMap.h"
#include "Loading/SEvacShade.h"
#include "Styling/CoreStyle.h"
#include "UI/Common/EvacInputKeysSubsystem.h"
#include "UI/Common/EvacTitleFit.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

// clang-format does not know the layout of declarative Slate.
// clang-format off

namespace EvacLoadingScreenWidget
{
	/** Returns the label of the "Continue" button for the input device in use. */
	FText GetContinueKey(TSharedPtr<FEvacLoadingProgress> Progress)
	{
		return Progress->bGamepad
			? UEvacInputKeysSubsystem::GetKeyName(EKeys::Gamepad_FaceButton_Bottom, Progress->GamepadLabels)
			: INVTEXT("ENTER");
	}
}

/** Places on the canvas of the screen, in layout units. */
namespace EvacLoadingLayout
{
	/** Distance of the text from the sides of the screen, same as in the menus. */
	constexpr float SideMargin = 120.f;

	// Anchors of the blocks, as fractions of the height, so a taller screen gives each block more room.
	const FAnchors TopLeft(0.f, 0.12f);
	const FAnchors TextLeft(0.f, 0.22f);
	const FAnchors BottomLeft(0.f, 0.955f);
	const FAnchors BottomRight(1.f, 0.955f);
	const FAnchors BottomAcross(0.f, 0.955f, 1.f, 0.955f);

	/** Alignments of a block: the middle of its left side or of its right side. */
	const FVector2D ByLeft(0.0, 0.5);
	const FVector2D ByRight(1.0, 0.5);

	/**
	 * Puts a block on the screen's canvas.
	 *
	 * @param Offset Position from the anchors, in layout units, plus the size if the block does not size itself.
	 * @param Alignment The point of the block that goes there, 0 to 1 on both axes.
	 * @param bAutoSize Whether the block sizes itself. False for one stretched between its anchors.
	 */
	void PlaceOnCanvas(const TSharedRef<SConstraintCanvas>& Canvas, const FAnchors& Anchors, const FMargin& Offset,
		const FVector2D& Alignment, const TSharedRef<SWidget>& Content, const bool bAutoSize = true)
	{
		Canvas->AddSlot().Anchors(Anchors).Offset(Offset).Alignment(Alignment).AutoSize(bAutoSize)[Content];
	}
}

void SEvacLoadingScreen::Construct(const FArguments& InArgs)
{
	Style = InArgs._Style;
	bBriefing = InArgs._bBriefing;
	Progress = InArgs._Progress;
	SetVisibility(EVisibility::SelfHitTestInvisible);
	const TArray<FText> PlaceNames = {
		UE_EVAC_UI_TEXT("Loading.Place1"), UE_EVAC_UI_TEXT("Loading.Place2"), UE_EVAC_UI_TEXT("Loading.Place3")
	};
	TArray<FText> Signs;
	for (const FText& Name : PlaceNames)
	{
		Signs.Add(Name.ToUpper());
	}

	const TSharedRef<SConstraintCanvas> Canvas = SNew(SConstraintCanvas);
	const FMargin LogoOffset(EvacLoadingLayout::SideMargin, 25.f, 0.f, 0.f);
	EvacLoadingLayout::PlaceOnCanvas(Canvas, EvacLoadingLayout::TopLeft, LogoOffset, EvacLoadingLayout::ByLeft,
		SNew(SImage).Image(Style->FindPicture(TEXT("Logo"))));
	if (bBriefing)
	{
		AddBriefing(Canvas, PlaceNames);
	}
	AddProgressLine(Canvas);
	if (bBriefing)
	{
		AddContinue(Canvas);
	}

	const FSlateFontInfo SignFont = Style->MakeFont(TEXT("Mono"), 13.8f);
	ChildSlot
	[
		SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SImage).Image(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"))).ColorAndOpacity(FEvacLoadingStyle::Ink)
			]
			+ SOverlay::Slot()
			[
				// Pictures without the route stay centered: the main menu centers its own, and the two overlap while the screen fades.
				SNew(SEvacRouteMap).Plate(Style->FindPicture(InArgs._Picture)).bCentered(!bBriefing).Progress(Progress)
			]
			+ SOverlay::Slot()
			[
				SNew(SEvacShade)
			]
			+ SOverlay::Slot()
			[
				SNew(SEvacRouteMap).bRoute(bBriefing).Font(SignFont).Names(Signs).Shown(Progress)
			]
			+ SOverlay::Slot()
			[
				Canvas
			]
	];
}

TSharedRef<SVerticalBox> SEvacLoadingScreen::MakeDistrict() const
{
	const FText District = UE_EVAC_UI_TEXT("Place.Name");
	const FString Words = District.ToUpper().ToString();
	const bool bTall = FEvacTitleFit::HasCyrillic(Words);
	// Max width of the name, in layout units. Its longest word has to fit, because lines break only between words.
	constexpr float TitleRoom = 760.f;
	FSlateFontInfo TitleFont = Style->MakeFont(TEXT("CondHeavy"), 92.f, bTall ? 0 : -27);
	FEvacTitleFit Fit;
	if (bTall)
	{
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		float Widest = 0.f;
		TArray<FString> Each;
		Words.ParseIntoArrayWS(Each);
		for (const FString& Word : Each)
		{
			Widest = FMath::Max(Widest, static_cast<float>(Measure->Measure(Word, TitleFont).X));
		}
		Fit = FEvacTitleFit::Get(Widest, TitleRoom);
		TitleFont.Size *= Fit.Size;
	}
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Font(TitleFont).ColorAndOpacity(FEvacLoadingStyle::Ivory).LineHeightPercentage(bTall ? 0.86f : 0.74f)
				.RenderTransform(FSlateRenderTransform(FScale2f(Fit.Squeeze, 1.f))).RenderTransformPivot(FVector2D(0.0, 0.0))
				.WrapTextAt(TitleRoom / Fit.Squeeze + 2.f).Text(District).TransformPolicy(ETextTransformPolicy::ToUpper)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, bTall ? 44.f : 59.f, 0.f, 40.f)
		[
			SNew(STextBlock).Font(Style->MakeFont(TEXT("Text"), 17.1f)).ColorAndOpacity(FLinearColor(0.527f, 0.558f, 0.565f))
				.LineHeightPercentage(1.2f).WrapTextAt(640.f).Text(UE_EVAC_UI_TEXT("Loading.Brief"))
		];
}

void SEvacLoadingScreen::AddBriefing(const TSharedRef<SConstraintCanvas>& Canvas, const TArray<FText>& PlaceNames) const
{
	const FSlateFontInfo Mono = Style->MakeFont(TEXT("Mono"), 12.7f, 158);
	const FMargin SectorOffset(EvacLoadingLayout::SideMargin, 59.f, 0.f, 0.f);
	EvacLoadingLayout::PlaceOnCanvas(Canvas, EvacLoadingLayout::TextLeft, SectorOffset, EvacLoadingLayout::ByLeft, SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SImage).Image(Style->FindPicture(TEXT("Slashes"))).ColorAndOpacity(FEvacLoadingStyle::Amber)
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 0.f, 0.f, 0.f)
		[
			SNew(STextBlock).Font(Mono).ColorAndOpacity(FEvacLoadingStyle::Amber).Text(UE_EVAC_UI_TEXT("Place.Sector"))
				.TransformPolicy(ETextTransformPolicy::ToUpper)
		]);

	// A place's name lights up once the route reaches it.
	const TSharedRef<SVerticalBox> Brief = MakeDistrict();
	const TArray<float> PlaceShares = SEvacRouteMap::GetPlaceShares();
	for (int32 Index = 0; Index < FMath::Min(PlaceShares.Num(), PlaceNames.Num()); ++Index)
	{
		const auto GetColor = [State = Progress, Share = PlaceShares[Index]](const FLinearColor& ReachedColor)
		{
			return FSlateColor(State->GetShown() >= Share ? ReachedColor : FEvacLoadingStyle::Gray);
		};
		Brief->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 14.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock).Font(Style->MakeFont(TEXT("Mono"), 13.f)).ColorAndOpacity_Lambda([GetColor]()
				{
					return GetColor(FEvacLoadingStyle::Amber);
				})
					.Text(FText::FromString(FString::Printf(TEXT("0%d"), Index + 1)))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(19.f, 0.f, 0.f, 0.f)
			[
				SNew(STextBlock).Font(Style->MakeFont(TEXT("CondSemi"), 17.1f, 93)).ColorAndOpacity_Lambda([GetColor]()
				{
					return GetColor(FEvacLoadingStyle::Ivory);
				})
					.Text(PlaceNames[Index]).TransformPolicy(ETextTransformPolicy::ToUpper)
			]
		];
	}
	const FMargin BriefOffset(EvacLoadingLayout::SideMargin, 66.f, 0.f, 0.f);
	EvacLoadingLayout::PlaceOnCanvas(Canvas, EvacLoadingLayout::TextLeft, BriefOffset, FVector2D::ZeroVector, Brief);
}

void SEvacLoadingScreen::AddProgressLine(const TSharedRef<SConstraintCanvas>& Canvas) const
{
	// Indexed by FEvacLoadingProgress::GetPhase.
	const TArray<FText> Phases = {
		UE_EVAC_UI_TEXT("Loading.Route"), UE_EVAC_UI_TEXT("Loading.District"), UE_EVAC_UI_TEXT("Loading.Squad"),
		UE_EVAC_UI_TEXT("Loading.Ready")
	};
	const FText Plain = UE_EVAC_UI_TEXT("Menu.Loading");
	const FText Shaders = UE_EVAC_UI_TEXT("Loading.Shaders");
	const bool bPhases = bBriefing;
	constexpr float TextsHeight = -104.f;
	const FMargin PhaseOffset(EvacLoadingLayout::SideMargin, TextsHeight, 0.f, 0.f);
	const FMargin PercentOffset(-EvacLoadingLayout::SideMargin, TextsHeight, 0.f, 0.f);
	EvacLoadingLayout::PlaceOnCanvas(Canvas, EvacLoadingLayout::BottomLeft, PhaseOffset, EvacLoadingLayout::ByLeft,
		SNew(STextBlock).Font(Style->MakeFont(TEXT("Mono"), 13.4f, 200)).TransformPolicy(ETextTransformPolicy::ToUpper)
		.ColorAndOpacity_Lambda([State = Progress, bPhases]()
		{
			const bool bReady = bPhases && State->GetShown() >= 1.f;
			return FSlateColor(bReady ? FEvacLoadingStyle::Amber : FEvacLoadingStyle::Ivory);
		})
		.Text_Lambda([State = Progress, Phases, Plain, Shaders, bPhases]()
		{
			if (State->bLongCompile)
			{
				return Shaders;
			}
			return bPhases ? Phases[FEvacLoadingProgress::GetPhase(State->GetShown())] : Plain;
		}));
	EvacLoadingLayout::PlaceOnCanvas(Canvas, EvacLoadingLayout::BottomRight, PercentOffset, EvacLoadingLayout::ByRight,
		SNew(STextBlock).Font(Style->MakeFont(TEXT("Cond"), 33.f)).ColorAndOpacity(FEvacLoadingStyle::Ivory)
		.Text_Lambda([State = Progress]()
		{
			return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::FloorToInt(State->GetShown() * 100.f)));
		}));
	const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
	const FMargin TrackOffset(EvacLoadingLayout::SideMargin, -69.f, EvacLoadingLayout::SideMargin, 5.f);
	EvacLoadingLayout::PlaceOnCanvas(Canvas, EvacLoadingLayout::BottomAcross, TrackOffset, FVector2D::ZeroVector, SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SImage).Image(White).ColorAndOpacity(FLinearColor(0.64f, 0.74f, 0.85f, 0.14f))
		]
		+ SOverlay::Slot()
		[
			SNew(SImage).Image(White).ColorAndOpacity(FEvacLoadingStyle::Ember).RenderTransformPivot(FVector2D(0.0, 0.5))
				.RenderTransform_Lambda([State = Progress]()
				{
					return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FScale2D(State->GetShown(), 1.f)));
				})
		], /*bAutoSize=*/false);
}

void SEvacLoadingScreen::AddContinue(const TSharedRef<SConstraintCanvas>& Canvas) const
{
	// Time to rise into place, s, and how far below it starts, in layout units.
	constexpr float RiseSeconds = 0.42f;
	constexpr float RiseDistance = 19.2f;
	// The arrows nudge sideways once per period, s, starting at this fraction of it and going this far, in layout units.
	constexpr float NudgePeriod = 1.6f;
	constexpr float NudgeFrom = 0.74f;
	constexpr float NudgeReach = 4.6f;
	const TSharedRef<double> Since = MakeShared<double>(-1.0);
	// Returns the time since "Continue" appeared, s. Negative while the screen is not waiting for the player.
	const auto GetShownTime = [State = Progress, Since]() -> float
	{
		if (!State->bWaiting || State->GetShown() < 1.f)
		{
			*Since = -1.0;
			return -1.f;
		}
		const double Now = FPlatformTime::Seconds();
		*Since = *Since < 0.0 ? Now : *Since;
		return static_cast<float>(Now - *Since);
	};
	// Nudges the arrows sideways and back.
	const auto GetArrowsTransform = [GetShownTime]() -> TOptional<FSlateRenderTransform>
	{
		const float Beat = FMath::Frac(FMath::Max(GetShownTime(), 0.f) / NudgePeriod);
		const bool bNudged = Beat > NudgeFrom;
		const float Nudge = bNudged ? NudgeReach * FMath::Sin(UE_PI * (Beat - NudgeFrom) / (1.f - NudgeFrom)) : 0.f;
		return FSlateRenderTransform(FVector2f(Nudge, 0.f));
	};
	// Static, because the border stores only a pointer to the brush.
	static const FSlateRoundedBoxBrush KeyPlate(FLinearColor::White, 4.f);
	const FMargin Offset(-EvacLoadingLayout::SideMargin, -20.f, 0.f, 0.f);
	EvacLoadingLayout::PlaceOnCanvas(Canvas, EvacLoadingLayout::BottomRight, Offset, EvacLoadingLayout::ByRight, SNew(SHorizontalBox)
		.Visibility_Lambda([GetShownTime]()
		{
			return GetShownTime() >= 0.f ? EVisibility::HitTestInvisible : EVisibility::Hidden;
		})
		.RenderTransform_Lambda([GetShownTime]()
		{
			const float Left = 1.f - UE::Evac::Widgets::EaseEntrance(GetShownTime() / RiseSeconds);
			return TOptional<FSlateRenderTransform>(FSlateRenderTransform(FVector2f(0.f, RiseDistance * Left)));
		})
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBorder).BorderImage(&KeyPlate).BorderBackgroundColor(FEvacLoadingStyle::Ember).Padding(FMargin(9.f, 4.f, 9.f, 5.f))
			[
				SNew(STextBlock).Font(Style->MakeFont(TEXT("Cond"), 13.5f, 40)).ColorAndOpacity(FEvacLoadingStyle::Ink)
					.Text_Static(&EvacLoadingScreenWidget::GetContinueKey, Progress)
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(19.f, 0.f, 17.f, 0.f)
		[
			SNew(STextBlock).Font(Style->MakeFont(TEXT("Cond"), 23.f, 87)).ColorAndOpacity(FEvacLoadingStyle::Ivory)
				.Text(UE_EVAC_UI_TEXT("Loading.Continue")).TransformPolicy(ETextTransformPolicy::ToUpper)
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SImage).Image(Style->FindPicture(TEXT("Next"))).ColorAndOpacity(FEvacLoadingStyle::Ivory)
				.RenderTransform_Lambda(GetArrowsTransform)
		]);
}
