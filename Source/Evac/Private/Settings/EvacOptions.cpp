#include "Settings/EvacOptions.h"

#include "Algo/Find.h"
#include "EvacUIText.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "Settings/EvacUserSettings.h"

namespace EvacOptions
{
	/** Frame rate limits, where 0 is no limit, and render scales in percent of the screen resolution, where 0 lets the engine pick. */
	const int32 FrameLimits[] = { 0, 30, 60, 90, 120, 144, 165, 240 };
	const int32 RenderScales[] = { 0, 50, 58, 67, 77, 87, 100 };

	/** Values of r.AntiAliasingMethod on offer: none, FXAA, TAA, TSR. */
	const int32 AntiAliasings[] = { 0, 1, 2, 4 };

	/** The engine's low, medium, high and epic. Its cinematic level is meant for renders, not for play. */
	const int32 Levels[] = { 0, 1, 2, 3 };

	const int32 LightingLevels[] = { UEvacUserSettings::LowestLighting, 2, 3 };

	const TCHAR* Languages[] = { TEXT("en"), TEXT("ru") };

	/** Returns a quality level's name as the player sees it, or "Custom" for a mix of levels. */
	FText GetLevelName(const int32 Level)
	{
		switch (Level)
		{
		case 0: return UE_EVAC_UI_TEXT("Option.Low");
		case 1: return UE_EVAC_UI_TEXT("Option.Medium");
		case 2: return UE_EVAC_UI_TEXT("Option.High");
		case 3:
		case 4: return UE_EVAC_UI_TEXT("Option.Epic");
		default: return UE_EVAC_UI_TEXT("Option.Custom");
		}
	}

	FText GetOnOffText(const bool bOn)
	{
		return bOn ? UE_EVAC_UI_TEXT("Option.On") : UE_EVAC_UI_TEXT("Option.Off");
	}

	/** One of the engine's quality groups: its option and the user settings functions that get and set its level. */
	struct FGroup
	{
		EEvacOption Option = EEvacOption::Count;
		int32 (UGameUserSettings::*Get)() const = nullptr;
		void (UGameUserSettings::*Set)(int32) = nullptr;
	};
	const FGroup Groups[] = {
		{ EEvacOption::Shadows, &UGameUserSettings::GetShadowQuality, &UGameUserSettings::SetShadowQuality },
		{ EEvacOption::Lighting, &UGameUserSettings::GetGlobalIlluminationQuality, &UGameUserSettings::SetGlobalIlluminationQuality },
		{ EEvacOption::Reflections, &UGameUserSettings::GetReflectionQuality, &UGameUserSettings::SetReflectionQuality },
		{ EEvacOption::Textures, &UGameUserSettings::GetTextureQuality, &UGameUserSettings::SetTextureQuality },
		{ EEvacOption::Effects, &UGameUserSettings::GetVisualEffectQuality, &UGameUserSettings::SetVisualEffectQuality },
		{ EEvacOption::Foliage, &UGameUserSettings::GetFoliageQuality, &UGameUserSettings::SetFoliageQuality },
		{ EEvacOption::ViewDistance, &UGameUserSettings::GetViewDistanceQuality, &UGameUserSettings::SetViewDistanceQuality },
	};

	/** Returns the quality group of an option, or null if it is not a quality option. */
	const FGroup* FindGroup(const EEvacOption Option)
	{
		return Algo::FindBy(Groups, Option, &FGroup::Option);
	}

	/** Engine quality groups without an option of their own. The overall level sets them too. */
	int32 (UGameUserSettings::* const Hidden[])() const = {
		&UGameUserSettings::GetAntiAliasingQuality,
		&UGameUserSettings::GetPostProcessingQuality,
		&UGameUserSettings::GetShadingQuality,
		&UGameUserSettings::GetLandscapeQuality,
	};

	/**
	 * Returns the level that all the quality groups share, or -1 for a mix. The engine's own function does not fit: it also
	 * compares the render scale, which is "Auto" by default, and would call everything at its highest a mix. The groups without
	 * an option count too, or they could stay low under an overall "Epic".
	 */
	int32 GetOverallLevel(const UGameUserSettings* Settings)
	{
		if (!IsValid(Settings))
		{
			return -1;
		}
		const int32 First = (Settings->*Groups[0].Get)();
		for (const FGroup& Group : Groups)
		{
			// Lighting never goes below medium, even when the overall level is low.
			const int32 Expected = Group.Option == EEvacOption::Lighting ? FMath::Max(First, UEvacUserSettings::LowestLighting) : First;
			if ((Settings->*Group.Get)() != Expected)
			{
				return -1;
			}
		}
		for (int32 (UGameUserSettings::* const Get)() const : Hidden)
		{
			if ((Settings->*Get)() != First)
			{
				return -1;
			}
		}
		return First;
	}

	/** Returns the render scale in percent of the screen resolution, or 0 if the engine picks it. */
	int32 GetRenderScale(const UGameUserSettings* Settings)
	{
		if (!IsValid(Settings))
		{
			return 0;
		}
		float Share = 0.f;
		float Value = 0.f;
		float Min = 0.f;
		float Max = 0.f;
		Settings->GetResolutionScaleInformationEx(Share, Value, Min, Max);
		return FMath::RoundToInt(Value);
	}

	/** Returns the index of the current language in Languages, or 0 if the game does not have it. */
	int32 GetCurrentLanguage()
	{
		const FString Now = FInternationalization::Get().GetCurrentLanguage()->GetTwoLetterISOLanguageName();
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Languages); ++Index)
		{
			if (Now == Languages[Index])
			{
				return Index;
			}
		}
		return 0;
	}

	/** Returns the name of a value of r.AntiAliasingMethod. */
	FText GetAntiAliasingText(const int32 Method)
	{
		switch (Method)
		{
		case 0: return UE_EVAC_UI_TEXT("Option.Off");
		case 1: return INVTEXT("FXAA");
		case 2: return INVTEXT("TAA");
		default: return INVTEXT("TSR");
		}
	}

	/** Steps an option that the game itself stores. Returns false for an option from the engine's user settings. */
	bool StepOwn(const EEvacOption Option, const int32 Direction, UEvacUserSettings* Settings)
	{
		if (!IsValid(Settings))
		{
			return false;
		}
		switch (Option)
		{
		case EEvacOption::Language:
		{
			const int32 Count = UE_ARRAY_COUNT(Languages);
			const int32 Next = (GetCurrentLanguage() + (Direction > 0 ? 1 : Count - 1)) % Count;
			UKismetInternationalizationLibrary::SetCurrentLanguageAndLocale(Languages[Next], /*SaveToConfig=*/true);
			return true;
		}
		case EEvacOption::LargeHUD:
			Settings->SetHUDLarge(!Settings->IsHUDLarge());
			return true;
		case EEvacOption::GamepadLabels:
		{
			const bool bXbox = Settings->GetGamepadLabels() == EEvacGamepadLabels::Xbox;
			Settings->SetGamepadLabels(bXbox ? EEvacGamepadLabels::PlayStation : EEvacGamepadLabels::Xbox);
			return true;
		}
		case EEvacOption::AntiAliasing:
			Settings->SetAntiAliasing(FEvacOptions::GetNextOf(AntiAliasings, Settings->GetAntiAliasing(), Direction));
			return true;
		case EEvacOption::MotionBlur:
			Settings->SetMotionBlur(!Settings->IsMotionBlurOn());
			return true;
		default:
			return false;
		}
	}
}

TConstArrayView<int32> FEvacOptions::GetLevelsOf(const EEvacOption Option)
{
	const bool bLighting = Option == EEvacOption::Lighting;
	return bLighting ? TConstArrayView<int32>(EvacOptions::LightingLevels) : TConstArrayView<int32>(EvacOptions::Levels);
}

int32 FEvacOptions::GetNextOf(const TConstArrayView<int32> Values, const int32 Current, const int32 Direction)
{
	if (Values.IsEmpty() || Direction == 0)
	{
		return Current;
	}
	const int32 Found = Values.IndexOfByKey(Current);
	if (Found != INDEX_NONE)
	{
		return Values[(Found + (Direction > 0 ? 1 : -1) + Values.Num()) % Values.Num()];
	}
	// Current lies between two values because something else has set it: take the neighbor on that side.
	if (Direction > 0)
	{
		for (const int32 Value : Values)
		{
			if (Value > Current)
			{
				return Value;
			}
		}
		return Values[0];
	}
	for (int32 Index = Values.Num() - 1; Index >= 0; --Index)
	{
		if (Values[Index] < Current)
		{
			return Values[Index];
		}
	}
	return Values.Last();
}

FText FEvacOptions::GetLabel(const EEvacOption Option)
{
	switch (Option)
	{
	case EEvacOption::Language: return UE_EVAC_UI_TEXT("Option.Language");
	case EEvacOption::LargeHUD: return UE_EVAC_UI_TEXT("Option.LargeHUD");
	case EEvacOption::GamepadLabels: return UE_EVAC_UI_TEXT("Option.GamepadLabels");
	case EEvacOption::VSync: return UE_EVAC_UI_TEXT("Option.VSync");
	case EEvacOption::FrameLimit: return UE_EVAC_UI_TEXT("Option.FrameLimit");
	case EEvacOption::Quality: return UE_EVAC_UI_TEXT("Option.Quality");
	case EEvacOption::AntiAliasing: return UE_EVAC_UI_TEXT("Option.AntiAliasing");
	case EEvacOption::RenderScale: return UE_EVAC_UI_TEXT("Option.RenderScale");
	case EEvacOption::Shadows: return UE_EVAC_UI_TEXT("Option.Shadows");
	case EEvacOption::Lighting: return UE_EVAC_UI_TEXT("Option.Lighting");
	case EEvacOption::Reflections: return UE_EVAC_UI_TEXT("Option.Reflections");
	case EEvacOption::Textures: return UE_EVAC_UI_TEXT("Option.Textures");
	case EEvacOption::Effects: return UE_EVAC_UI_TEXT("Option.Effects");
	case EEvacOption::Foliage: return UE_EVAC_UI_TEXT("Option.Foliage");
	case EEvacOption::ViewDistance: return UE_EVAC_UI_TEXT("Option.ViewDistance");
	case EEvacOption::MotionBlur: return UE_EVAC_UI_TEXT("Option.MotionBlur");
	default: return FText::GetEmpty();
	}
}

FText FEvacOptions::GetValue(const EEvacOption Option)
{
	const UEvacUserSettings* Settings = UEvacUserSettings::Get();
	if (!IsValid(Settings))
	{
		return FText::GetEmpty();
	}
	if (const EvacOptions::FGroup* Group = EvacOptions::FindGroup(Option))
	{
		return EvacOptions::GetLevelName((Settings->*Group->Get)());
	}
	switch (Option)
	{
	case EEvacOption::Language:
		// Each language is shown by its own name, whatever the current one is.
		return EvacOptions::GetCurrentLanguage() == 1 ? INVTEXT("Русский") : INVTEXT("English");
	case EEvacOption::LargeHUD: return EvacOptions::GetOnOffText(Settings->IsHUDLarge());
	case EEvacOption::GamepadLabels:
		return Settings->GetGamepadLabels() == EEvacGamepadLabels::PlayStation ? INVTEXT("PlayStation") : INVTEXT("Xbox");
	case EEvacOption::VSync: return EvacOptions::GetOnOffText(Settings->IsVSyncEnabled());
	case EEvacOption::FrameLimit:
	{
		const int32 Limit = FMath::RoundToInt(Settings->GetFrameRateLimit());
		return Limit > 0 ? FText::AsNumber(Limit) : UE_EVAC_UI_TEXT("Option.Unlimited");
	}
	case EEvacOption::Quality: return EvacOptions::GetLevelName(EvacOptions::GetOverallLevel(Settings));
	case EEvacOption::AntiAliasing: return EvacOptions::GetAntiAliasingText(Settings->GetAntiAliasing());
	case EEvacOption::RenderScale:
	{
		const int32 Scale = EvacOptions::GetRenderScale(Settings);
		return Scale > 0 ? FText::Format(INVTEXT("{0}%"), Scale) : UE_EVAC_UI_TEXT("Option.Auto");
	}
	case EEvacOption::MotionBlur: return EvacOptions::GetOnOffText(Settings->IsMotionBlurOn());
	default: return FText::GetEmpty();
	}
}

void FEvacOptions::Step(const EEvacOption Option, const int32 Direction)
{
	UEvacUserSettings* Settings = UEvacUserSettings::Get();
	if (!IsValid(Settings) || Direction == 0 || EvacOptions::StepOwn(Option, Direction, Settings))
	{
		return;
	}
	if (const EvacOptions::FGroup* Group = EvacOptions::FindGroup(Option))
	{
		(Settings->*Group->Set)(GetNextOf(GetLevelsOf(Option), (Settings->*Group->Get)(), Direction));
		Settings->ApplyNonResolutionSettings();
		Settings->SaveSettings();
		return;
	}
	switch (Option)
	{
	case EEvacOption::VSync:
		Settings->SetVSyncEnabled(!Settings->IsVSyncEnabled());
		break;
	case EEvacOption::FrameLimit:
		Settings->SetFrameRateLimit(GetNextOf(EvacOptions::FrameLimits, FMath::RoundToInt(Settings->GetFrameRateLimit()), Direction));
		break;
	case EEvacOption::Quality:
	{
		const int32 Level = EvacOptions::GetOverallLevel(Settings);
		// From a mix of levels, step to a middle one instead of an end.
		const int32 FromMix = Direction > 0 ? 2 : 1;
		Settings->SetOverallScalabilityLevel(Level < 0 ? FromMix : GetNextOf(EvacOptions::Levels, Level, Direction));
		break;
	}
	case EEvacOption::RenderScale:
		Settings->SetResolutionScaleValueEx(GetNextOf(EvacOptions::RenderScales, EvacOptions::GetRenderScale(Settings), Direction));
		break;
	default:
		return;
	}
	Settings->ApplyNonResolutionSettings();
	Settings->SaveSettings();
}
