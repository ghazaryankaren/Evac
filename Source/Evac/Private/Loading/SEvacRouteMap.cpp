#include "Loading/SEvacRouteMap.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Loading/EvacLoadingProgress.h"
#include "Loading/EvacLoadingStyle.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

/** The route on the district picture. Lengths are in pixels of the picture, positions along the route in points of Road. */
namespace EvacRoute
{
	constexpr float PictureWidth = 1672.f;

	/** Fraction of the screen height above the progress line, which SEvacLoadingScreen places. */
	constexpr float RoomAboveProgress = 0.89f;

	/** Points along the left side of the flyover in the picture. GetPointAt runs a smooth curve through them. */
	const FVector2f Road[] = { { 803.f, 763.f }, { 827.f, 700.f }, { 854.f, 640.f }, { 879.f, 592.f }, { 914.f, 538.f }, { 957.f, 489.f },
		{ 1009.f, 443.f }, { 1070.f, 401.f }, { 1152.f, 348.f }, { 1233.f, 296.f }, { 1315.f, 248.f }, { 1360.f, 219.f } };
	constexpr int32 LastPoint = UE_ARRAY_COUNT(Road) - 1;

	/** Points of the road where the three places are. */
	constexpr int32 Places[] = { 0, 6, LastPoint };

	/** Line widths: the dark under the road, the dashes ahead, the glow and the line behind, the light running along it. */
	constexpr float ShadowWidth = 7.f;
	constexpr float DashWidth = 3.f;
	constexpr float GlowWidth = 12.f;
	constexpr float LineWidth = 5.f;
	constexpr float LightWidth = 3.f;

	/** Spacing and length of the dashes, in road points. */
	constexpr float DashStep = 0.33f;
	constexpr float DashLength = 0.16f;

	/** Spacing and length of the lights, in road points, and their speed, in road points per second. */
	constexpr float LightStep = 0.6f;
	constexpr float LightLength = 0.075f;
	constexpr float LightSpeed = 0.49f;

	/** The ring spreading from the landing zone: rings per second and final radius as a fraction of the screen height. */
	constexpr float LandingRingRate = 0.45f;
	constexpr float LandingRingReach = 0.23f;
	constexpr float LandingRingOpacity = 0.75f;
	constexpr int32 LandingRingSides = 72;

	/** The ring around a reached place: rings per second, starting radius and growth. */
	constexpr float PlaceRingRate = 0.46f;
	constexpr float PlaceRingRadius = 22.f;
	constexpr float PlaceRingGrowth = 18.f;
	constexpr float PlaceRingWidth = 1.5f;
	constexpr int32 PlaceRingSides = 40;

	/** Sides of the three diamonds that make up a place's sign: the edge, the dark fill and the middle. */
	constexpr float SignEdge = 33.f;
	constexpr float SignDark = 30.f;
	constexpr float SignMiddle = 14.f;

	/** The plate with a place's name, in layout units: gap from the sign, height, room around the text, stripe width. */
	constexpr float PlateGap = 39.f;
	constexpr float PlateHeight = 42.f;
	constexpr float PlateRoom = 28.f;
	constexpr float PlateStripe = 3.5f;

	/** Returns the point of the route at Along, in points of Road. Scale is layout units per pixel. */
	FVector2f GetPointAt(const float Along, const float Scale)
	{
		const int32 From = FMath::Clamp(FMath::FloorToInt(Along), 0, LastPoint - 1);
		const FVector2f P1 = Road[From];
		const FVector2f P2 = Road[From + 1];
		// Past its ends the road goes straight on.
		const FVector2f P0 = From > 0 ? Road[From - 1] : P1 * 2.f - P2;
		const FVector2f P3 = From + 2 <= LastPoint ? Road[From + 2] : P2 * 2.f - P1;
		const float T = FMath::Clamp(Along - From, 0.f, 1.f);
		// A Catmull-Rom spline through the four points.
		const FVector2f Linear = (P2 - P0) * T;
		const FVector2f Square = (P0 * 2.f - P1 * 5.f + P2 * 4.f - P3) * (T * T);
		const FVector2f Cube = (P1 * 3.f - P0 - P2 * 3.f + P3) * (T * T * T);
		return (P1 * 2.f + Linear + Square + Cube) * (0.5f * Scale);
	}

	/**
	 * Returns the points of a closed ring.
	 *
	 * @param Middle In layout units.
	 * @param Radius Before Scale is applied.
	 * @param Scale Converts Radius to layout units.
	 */
	TArray<FVector2f> MakeRing(const FVector2f& Middle, const float Radius, const float Scale, const int32 Sides)
	{
		TArray<FVector2f> Ring;
		for (int32 Corner = 0; Corner <= Sides; ++Corner)
		{
			const float Angle = Corner * UE_TWO_PI / static_cast<float>(Sides);
			Ring.Add(Middle + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius * Scale);
		}
		return Ring;
	}
}

/** What all the drawing in one OnPaint call shares. Positions and sizes are in layout units. Must not outlive the call. */
struct FEvacRouteBrushwork
{
	void DrawBox(const int32 Layer, const FVector2f& Corner, const FVector2f& Extent, const FLinearColor& Color) const
	{
		const FPaintGeometry Place = Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Corner));
		FSlateDrawElement::MakeBox(OutElements, Layer, Place, White, ESlateDrawEffect::None, Color * Tint);
	}

	/** Draws a filled square standing on its corner. */
	void DrawDiamond(const int32 Layer, const FVector2f& Middle, const float Side, const FLinearColor& Color) const
	{
		constexpr float EighthOfTurn = UE_PI / 4.f;
		const FVector2f Extent(Side, Side);
		const FPaintGeometry Place = Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Middle - Extent * 0.5f));
		FSlateDrawElement::MakeRotatedBox(OutElements, Layer, Place, White, ESlateDrawEffect::None, EighthOfTurn,
			TOptional<FVector2f>(), FSlateDrawElement::RelativeToElement, Color * Tint);
	}

	/** Draws a line through the points, or nothing if there are fewer than two. Width is in pixels of the district picture. */
	void DrawLines(const int32 Layer, TArray<FVector2f> Points, const FLinearColor& Color, const float Width) const
	{
		if (Points.Num() > 1)
		{
			FSlateDrawElement::MakeLines(OutElements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None,
				Color * Tint, /*bAntialias=*/true, Width * Scale);
		}
	}

	FSlateWindowElementList& OutElements;
	const FGeometry& Geometry;
	const FSlateBrush* White = nullptr;

	/** Color and opacity of the whole widget. The Draw functions multiply their Color by it. */
	FLinearColor Tint;

	FVector2f Size;

	/** Layout units per pixel of the district picture. */
	float Scale = 1.f;
};

namespace
{
	/** Paints a faint grid that fades out on the left, under the briefing text. Takes one layer. */
	void PaintGrid(const FEvacRouteBrushwork& Brushwork, const int32 Layer)
	{
		const FLinearColor Grid(0.65f, 0.73f, 0.7f, 0.05f);
		// Where the grid starts and where it reaches full strength, as fractions of the width.
		constexpr float GridFrom = 0.18f;
		constexpr float GridWhole = 0.44f;
		// Number of lines, their spacing and the position of the first one, in pixels of the picture.
		constexpr int32 LineCount = 19;
		constexpr float LineStep = 94.f;
		constexpr float FirstLine = 6.f;
		const FVector2f Size = Brushwork.Size;
		TArray<FSlateGradientStop> Across;
		for (const FVector2f& Stop : { FVector2f(GridFrom, 0.f), FVector2f(GridWhole, 1.f), FVector2f(1.f, 1.f) })
		{
			Across.Emplace(FVector2f(Stop.X * Size.X, 0.f), Grid.CopyWithNewOpacity(Grid.A * Stop.Y) * Brushwork.Tint);
		}
		for (int32 Line = 0; Line < LineCount; ++Line)
		{
			const float Position = (Line * LineStep + FirstLine) * Brushwork.Scale;
			const float Strength = FMath::Clamp((Position / Size.X - GridFrom) / (GridWhole - GridFrom), 0.f, 1.f);
			Brushwork.DrawBox(Layer, FVector2f(Position, 0.f), FVector2f(1.f, Size.Y), Grid.CopyWithNewOpacity(Grid.A * Strength));
			FSlateDrawElement::MakeGradient(Brushwork.OutElements, Layer,
				Brushwork.Geometry.ToPaintGeometry(FVector2f(Size.X, 1.f), FSlateLayoutTransform(FVector2f(0.f, Position))), Across,
				Orient_Vertical, ESlateDrawEffect::None);
		}
	}

	/** Paints a band of light, with a bright line in its middle, that sweeps the map from left to right. Takes one layer. */
	void PaintScan(const FEvacRouteBrushwork& Brushwork, const int32 Layer, const float Time)
	{
		const FVector2f Size = Brushwork.Size;
		const FLinearColor Light = FLinearColor::FromSRGBColor(FColor(240, 181, 140));
		// Passes per second, then how far the band travels and where it starts, as fractions of the width.
		constexpr float PassRate = 0.112f;
		constexpr float PassWay = 1.48f;
		constexpr float PassFrom = -0.24f;
		// Half-widths of the band and of its bright line, as fractions of the width.
		constexpr float BandReach = 0.25f;
		constexpr float LineReach = 0.0045f;
		const float Middle = (FMath::Frac(Time * PassRate) * PassWay + PassFrom) * Size.X;
		// Paints a gradient mirrored around the middle. Half lists its stops from the middle out: the distance as a fraction of
		// Reach, and the opacity there.
		const auto PaintBand = [&Brushwork, &Size, &Light, Layer, Middle](float Reach, TConstArrayView<FVector2f> Half) -> void
		{
			TArray<FSlateGradientStop> Stops;
			for (int32 Index = Half.Num() - 1; Index > 0; --Index)
			{
				Stops.Emplace(FVector2f((1.f - Half[Index].X) * Reach, 0.f), Light.CopyWithNewOpacity(Half[Index].Y) * Brushwork.Tint);
			}
			for (const FVector2f& Each : Half)
			{
				Stops.Emplace(FVector2f((1.f + Each.X) * Reach, 0.f), Light.CopyWithNewOpacity(Each.Y) * Brushwork.Tint);
			}
			FSlateDrawElement::MakeGradient(Brushwork.OutElements, Layer,
				Brushwork.Geometry.ToPaintGeometry(FVector2f(2.f * Reach, Size.Y), FSlateLayoutTransform(FVector2f(Middle - Reach, 0.f))),
				Stops, Orient_Vertical, ESlateDrawEffect::None);
		};
		const FVector2f Band[] = { { 0.f, 0.092f }, { 0.12f, 0.057f }, { 0.28f, 0.03f }, { 0.56f, 0.01f }, { 1.f, 0.f } };
		const FVector2f BrightLine[] = { { 0.f, 0.31f }, { 0.35f, 0.12f }, { 1.f, 0.f } };
		PaintBand(BandReach * Size.X, Band);
		PaintBand(LineReach * Size.X, BrightLine);
	}

	/**
	 * Paints the road ahead dashed and the part behind in orange, with light running along it. Takes five layers.
	 *
	 * @param Layer The lowest layer.
	 * @param Traveled How far the route is drawn, in road points.
	 * @param Time Time since the screen appeared, s.
	 */
	void PaintRoad(const FEvacRouteBrushwork& Brushwork, const int32 Layer, const float Traveled, const float Time)
	{
		// Straight segments of the curve between two road points.
		constexpr int32 PartsPerPoint = 8;
		constexpr float RoadEnd = static_cast<float>(EvacRoute::LastPoint);
		const float Scale = Brushwork.Scale;
		TArray<FVector2f> Whole;
		TArray<FVector2f> Behind;
		for (int32 Index = 0; Index <= EvacRoute::LastPoint * PartsPerPoint; ++Index)
		{
			const float Along = static_cast<float>(Index) / PartsPerPoint;
			Whole.Add(EvacRoute::GetPointAt(Along, Scale));
			if (Along <= Traveled)
			{
				Behind.Add(Whole.Last());
			}
		}
		if (Traveled < RoadEnd)
		{
			Behind.Add(EvacRoute::GetPointAt(Traveled, Scale));
		}
		Brushwork.DrawLines(Layer, Whole, FLinearColor(0.005f, 0.007f, 0.009f, 0.63f), EvacRoute::ShadowWidth);
		for (float Along = Traveled; Along < RoadEnd; Along += EvacRoute::DashStep)
		{
			const FVector2f DashEnd = EvacRoute::GetPointAt(FMath::Min(Along + EvacRoute::DashLength, RoadEnd), Scale);
			Brushwork.DrawLines(Layer + 1, { EvacRoute::GetPointAt(Along, Scale), DashEnd }, FLinearColor(1.f, 1.f, 1.f, 0.6f),
				EvacRoute::DashWidth);
		}
		Brushwork.DrawLines(Layer + 2, Behind, FLinearColor(1.f, 0.08f, 0.f, 0.3f), EvacRoute::GlowWidth);
		Brushwork.DrawLines(Layer + 3, Behind, FLinearColor(1.f, 0.125f, 0.024f, 1.f), EvacRoute::LineWidth);
		const float FirstLight = FMath::Fmod(Time * EvacRoute::LightSpeed, EvacRoute::LightStep);
		for (float Along = FirstLight; Along < Traveled; Along += EvacRoute::LightStep)
		{
			const FVector2f LightEnd = EvacRoute::GetPointAt(FMath::Min(Along + EvacRoute::LightLength, Traveled), Scale);
			Brushwork.DrawLines(Layer + 4, { EvacRoute::GetPointAt(Along, Scale), LightEnd }, FLinearColor(1.f, 0.9f, 0.62f, 1.f),
				EvacRoute::LightWidth);
		}
	}

	/** Paints a wide ring that spreads from the landing zone and fades. Takes one layer. */
	void PaintLandingRing(const FEvacRouteBrushwork& Brushwork, const int32 Layer, const float Time)
	{
		const float Wave = FMath::Frac(Time * EvacRoute::LandingRingRate);
		const FVector2f Middle = EvacRoute::Road[EvacRoute::LastPoint] * Brushwork.Scale;
		const float Radius = Wave * EvacRoute::LandingRingReach * Brushwork.Size.Y;
		const FLinearColor Color(0.888f, 0.0638f, 0.006f, EvacRoute::LandingRingOpacity * (1.f - Wave));
		Brushwork.DrawLines(Layer, EvacRoute::MakeRing(Middle, Radius, 1.f, EvacRoute::LandingRingSides), Color, EvacRoute::DashWidth);
	}
}

void SEvacRouteMap::Construct(const FArguments& InArgs)
{
	Plate = InArgs._Plate;
	bCentered = InArgs._bCentered;
	bRoute = InArgs._bRoute;
	Font = InArgs._Font;
	Names = InArgs._Names;
	Progress = InArgs._Progress;
	Shown = InArgs._Shown;
	Born = FPlatformTime::Seconds();
	SetCanTick(false);
	ForceVolatile(true);
}

TArray<float> SEvacRouteMap::GetPlaceShares()
{
	TArray<float> Shares;
	for (const int32 Point : EvacRoute::Places)
	{
		Shares.Add(static_cast<float>(Point) / EvacRoute::LastPoint);
	}
	return Shares;
}

FFloatInterval SEvacRouteMap::GetPlaceHeights()
{
	FFloatInterval Heights;
	for (const int32 Point : EvacRoute::Places)
	{
		Heights.Include(EvacRoute::Road[Point].Y * FEvacLoadingStyle::DesignWidth / EvacRoute::PictureWidth);
	}
	return Heights;
}

FSlateLayoutTransform SEvacRouteMap::GetCover(const FVector2f& Screen, const bool bCentered)
{
	const FVector2f Design(FEvacLoadingStyle::DesignWidth, FEvacLoadingStyle::DesignHeight);
	const float Scale = FMath::Max(Screen.X / Design.X, Screen.Y / Design.Y);
	const FVector2f Hidden = Design * Scale - Screen;
	float HiddenAbove = Hidden.Y * 0.5f;
	if (!bCentered)
	{
		// Cut evenly, a 21:9 screen would have the lowest place on the progress line.
		const float PlacesMiddle = GetPlaceHeights().Interpolate(0.5f) * Scale;
		const float RoomMiddle = Screen.Y * EvacRoute::RoomAboveProgress * 0.5f;
		HiddenAbove = FMath::Clamp(PlacesMiddle - RoomMiddle, 0.f, Hidden.Y);
	}
	return FSlateLayoutTransform(Scale, FVector2f(Hidden.X * -0.5f, -HiddenAbove));
}

FVector2D SEvacRouteMap::ComputeDesiredSize(float) const
{
	return FVector2D(FEvacLoadingStyle::DesignWidth, FEvacLoadingStyle::DesignHeight);
}

int32 SEvacRouteMap::OnPaint(const FPaintArgs& Args, const FGeometry& Screen, const FSlateRect& Culling, FSlateWindowElementList& Out,
	const int32 Layer, const FWidgetStyle& Style, const bool bParentEnabled) const
{
	const FVector2f ScreenSize(Screen.GetLocalSize());
	if (ScreenSize.GetMin() <= 0.f)
	{
		return Layer;
	}
	const FVector2f Size(FEvacLoadingStyle::DesignWidth, FEvacLoadingStyle::DesignHeight);
	const FGeometry Geometry = Screen.MakeChild(Size, GetCover(ScreenSize, bCentered));
	float Share = 0.f;
	if (Progress.IsValid())
	{
		Share = Progress->Advance();
	}
	else if (Shown.IsValid())
	{
		Share = Shown->GetShown();
	}
	const float Time = static_cast<float>(FPlatformTime::Seconds() - Born);
	const FLinearColor Tint = Style.GetColorAndOpacityTint();
	if (Plate != nullptr)
	{
		FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(), Plate, ESlateDrawEffect::None, Tint);
	}
	if (!bRoute)
	{
		return Layer;
	}
	const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
	const FEvacRouteBrushwork Brushwork{ Out, Geometry, White, Tint, Size, Size.X / EvacRoute::PictureWidth };
	const float Traveled = Share * EvacRoute::LastPoint;
	// The grid and the scan share a layer, and the landing ring shares the lowest one of the road. The comment of each function
	// says how many layers it takes.
	PaintGrid(Brushwork, Layer + 1);
	PaintScan(Brushwork, Layer + 1, Time);
	PaintRoad(Brushwork, Layer + 2, Traveled, Time);
	PaintLandingRing(Brushwork, Layer + 2, Time);
	PaintPlaces(Brushwork, Layer + 7, Traveled, Time);
	return Layer + 10;
}

void SEvacRouteMap::PaintPlaces(const FEvacRouteBrushwork& Brushwork, const int32 Layer, const float Traveled, const float Time) const
{
	const float Scale = Brushwork.Scale;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(EvacRoute::Places); ++Index)
	{
		const int32 Point = EvacRoute::Places[Index];
		const FVector2f Middle = EvacRoute::Road[Point] * Scale;
		const bool bReached = Point <= Traveled + UE_KINDA_SMALL_NUMBER;
		const FLinearColor Accent = bReached ? FLinearColor(1.f, 0.12f, 0.024f, 1.f) : FLinearColor(0.56f, 0.6f, 0.58f, 1.f);
		if (bReached)
		{
			const float Wave = FMath::Frac(Time * EvacRoute::PlaceRingRate);
			const float Radius = EvacRoute::PlaceRingRadius + EvacRoute::PlaceRingGrowth * Wave;
			Brushwork.DrawLines(Layer, EvacRoute::MakeRing(Middle, Radius, Scale, EvacRoute::PlaceRingSides),
				Accent.CopyWithNewOpacity(1.f - Wave), EvacRoute::PlaceRingWidth);
		}
		Brushwork.DrawDiamond(Layer + 1, Middle, EvacRoute::SignEdge * Scale, Accent);
		Brushwork.DrawDiamond(Layer + 2, Middle, EvacRoute::SignDark * Scale, FEvacLoadingStyle::Ink);
		Brushwork.DrawDiamond(Layer + 3, Middle, EvacRoute::SignMiddle * Scale, Accent);
		if (Names.IsValidIndex(Index))
		{
			// The last place is near the right edge of the screen.
			const bool bLeft = Point == EvacRoute::LastPoint;
			PaintPlaceName(Brushwork, Layer + 1, Names[Index], Middle, bLeft, Accent);
		}
	}
}

void SEvacRouteMap::PaintPlaceName(const FEvacRouteBrushwork& Brushwork, const int32 Layer, const FText& Name,
	const FVector2f& Sign, const bool bLeft, const FLinearColor& Accent) const
{
	using namespace EvacRoute;
	// Leave a little more room on the side of the stripe.
	const float TextInset = bLeft ? 13.f : 16.f;
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FVector2f TextSize(Measure->Measure(Name, Font));
	const float Width = TextSize.X + PlateRoom;
	const FVector2f Corner(Sign.X + (bLeft ? -PlateGap - Width : PlateGap), Sign.Y - PlateHeight * 0.5f);
	Brushwork.DrawBox(Layer, Corner, FVector2f(Width, PlateHeight), FLinearColor(0.0033f, 0.0052f, 0.007f, 0.93f));
	const float StripeX = bLeft ? Corner.X + Width - PlateStripe : Corner.X;
	Brushwork.DrawBox(Layer + 1, FVector2f(StripeX, Corner.Y), FVector2f(PlateStripe, PlateHeight), Accent);
	const FVector2f TextCorner = Corner + FVector2f(TextInset, (PlateHeight - TextSize.Y) * 0.5f);
	const FPaintGeometry TextPlace = Brushwork.Geometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(TextCorner));
	FSlateDrawElement::MakeText(Brushwork.OutElements, Layer + 1, TextPlace, Name, Font, ESlateDrawEffect::None,
		FEvacLoadingStyle::Ivory * Brushwork.Tint);
}
