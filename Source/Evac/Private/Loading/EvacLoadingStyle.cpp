#include "Loading/EvacLoadingStyle.h"

#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Evac.h"
#include "EvacUIText.h"
#include "Internationalization/StringTable.h"

const FLinearColor FEvacLoadingStyle::Ink = FLinearColor::FromSRGBColor(FColor(7, 11, 12));
const FLinearColor FEvacLoadingStyle::Ivory = FLinearColor::FromSRGBColor(FColor(243, 241, 233));
const FLinearColor FEvacLoadingStyle::Gray = FLinearColor::FromSRGBColor(FColor(154, 158, 158));
const FLinearColor FEvacLoadingStyle::Ember = FLinearColor::FromSRGBColor(FColor(255, 89, 41));
const FLinearColor FEvacLoadingStyle::Amber = FLinearColor::FromSRGBColor(FColor(255, 113, 64));

void FEvacLoadingStyle::Load()
{
	const TCHAR* FontPath = TEXT("/Game/Evac/UI/Fonts/F_Evac.F_Evac");
	Font = LoadObject<UFont>(nullptr, FontPath);
	if (!IsValid(Font))
	{
		UE_LOG(LogEvac, Warning, TEXT("Loading screen: the font %s did not load"), FontPath);
	}
	const TCHAR* TextsPath = TEXT(UE_EVAC_UI_TABLE);
	Texts = LoadObject<UStringTable>(nullptr, TextsPath);
	if (!IsValid(Texts))
	{
		UE_LOG(LogEvac, Warning, TEXT("Loading screen: the texts %s did not load"), TextsPath);
	}
	const FVector2D DesignSize(DesignWidth, DesignHeight);

	/** A picture: its name in Brushes, its asset and its size in layout units. */
	struct FPicture
	{
		const TCHAR* Name = nullptr;
		const TCHAR* Path = nullptr;
		FVector2D Size;
	};
	const FPicture Pictures[] = {
		{ TEXT("Map"), TEXT("/Game/Evac/UI/Plates/T_UI_Plate_Map"), DesignSize },
		{ TEXT("Title"), TEXT("/Game/Evac/UI/Plates/T_UI_Plate_Title"), DesignSize },
		{ TEXT("Garage"), TEXT("/Game/Evac/UI/Plates/T_UI_Plate_Garage"), DesignSize },
		{ TEXT("Logo"), TEXT("/Game/Evac/UI/Textures/T_UI_Logo"), FVector2D(144.0, 49.5) },
		{ TEXT("Slashes"), TEXT("/Game/Evac/UI/Textures/T_UI_Slashes"), FVector2D(44.0, 18.0) },
		{ TEXT("Next"), TEXT("/Game/Evac/UI/Icons2/T_UI_Next"), FVector2D(30.0, 30.0) }
	};
	for (const FPicture& Picture : Pictures)
	{
		FSlateBrush& Brush = Brushes.Add(Picture.Name);
		if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, Picture.Path))
		{
			Brush.SetResourceObject(Texture);
			Brush.ImageSize = Picture.Size;
		}
		else
		{
			UE_LOG(LogEvac, Warning, TEXT("Loading screen: the picture %s did not load, its place stays empty"), Picture.Path);
			Brush.DrawAs = ESlateBrushDrawType::NoDrawType;
		}
	}
}

FSlateFontInfo FEvacLoadingStyle::MakeFont(const TCHAR* Face, const float Points, const int32 Spacing /*= 0*/) const
{
	FSlateFontInfo Info;
	Info.FontObject = Font;
	Info.TypefaceFontName = IsValid(Font) ? FName(Face) : NAME_None;
	Info.Size = Points;
	Info.LetterSpacing = Spacing;
	return Info;
}

const FSlateBrush* FEvacLoadingStyle::FindPicture(const FName Name) const
{
	return Brushes.Find(Name);
}
