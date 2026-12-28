#include "Loading/EvacLoadingScreen.h"

#include "CommonInputSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/UserInterfaceSettings.h"
#include "Engine/World.h"
#include "Evac.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "Loading/EvacContinueWatch.h"
#include "Loading/EvacLoadingProgress.h"
#include "Loading/EvacLoadingReadiness.h"
#include "Loading/SEvacLoadingScreen.h"
#include "Misc/PackageName.h"
#include "MoviePlayer.h"
#include "Settings/EvacMapSettings.h"
#include "ShaderPipelineCache.h"
#include "UI/Common/EvacInputKeysSubsystem.h"
#include "UnrealEngine.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/SWidget.h"

static TAutoConsoleVariable<int32> CVarEvacLoadingContinue(TEXT("Evac.Loading.Continue"), 1,
	TEXT("The briefing before the game waits for Enter: 0 never, 1 outside the editor, 2 in the editor too."));

namespace
{
	constexpr float ScreenFadeTime = 0.45f;

	/** Fraction of the progress line for loading the map itself. The rest is for streaming and the squad. */
	constexpr float LoadShare = 0.7f;

	/** The progress line stops here until everything is ready. */
	constexpr float AlmostReady = 0.99f;

	/** Compares map names, ignoring their paths. Map may have a PIE prefix. */
	bool IsSameMap(const FString& Map, const FString& Other)
	{
		return FPackageName::GetShortName(UWorld::RemovePIEPrefix(Map)) == FPackageName::GetShortName(Other);
	}

	bool IsGameMap(const FString& Map)
	{
		return IsSameMap(Map, UEvacMapSettings::GetGameMap());
	}
}

UEvacLoadingScreen* UEvacLoadingScreen::Get(const UObject* WorldContext)
{
	if (!IsValid(GEngine))
	{
		return nullptr;
	}
	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull);
	return IsValid(World) ? UGameInstance::GetSubsystem<UEvacLoadingScreen>(World->GetGameInstance()) : nullptr;
}

void UEvacLoadingScreen::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (GetGameInstance()->IsDedicatedServerInstance() || IsRunningCommandlet())
	{
		return;
	}
	// Loaded synchronously, unlike the rest of the UI: the screen must be complete before the first map starts to load, and that
	// can happen right after this call.
	Style.Load();
	FCoreUObjectDelegates::PreLoadMapWithContext.AddUObject(this, &UEvacLoadingScreen::OnPreLoadMap);
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UEvacLoadingScreen::OnMapLoaded);
	FWorldDelegates::OnSeamlessTravelStart.AddUObject(this, &UEvacLoadingScreen::OnSeamlessTravelStart);
}

void UEvacLoadingScreen::Deinitialize()
{
	FCoreUObjectDelegates::PreLoadMapWithContext.RemoveAll(this);
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
	FWorldDelegates::OnSeamlessTravelStart.RemoveAll(this);
	Hide();
	Super::Deinitialize();
}

void UEvacLoadingScreen::SetDestination(const FString& Map)
{
	// The name can come with options: "L_Evac?listen".
	FString Name = Map;
	Map.Split(TEXT("?"), &Name, nullptr);
	if (Progress && Destination == Name)
	{
		return;
	}
	Destination = Name;
	bBriefing = IsGameMap(Name);
	Progress = MakeShared<FEvacLoadingProgress>();
	ContinueFor = 0.f;
}

bool UEvacLoadingScreen::ShouldWaitForPlayer() const
{
	const int32 Mode = CVarEvacLoadingContinue.GetValueOnGameThread();
	// See the help of Evac.Loading.Continue.
	const bool bAlways = Mode >= 2;
	const bool bInBuiltGame = Mode == 1 && !GIsEditor;
	return bBriefing && (bAlways || bInBuiltGame);
}

TSharedRef<SWidget> UEvacLoadingScreen::MakeScreen() const
{
	const TCHAR* PlateName = TEXT("Title");
	if (bBriefing)
	{
		PlateName = TEXT("Map");
	}
	else if (IsSameMap(Destination, UEvacMapSettings::GetLobbyMap()))
	{
		PlateName = TEXT("Garage");
	}
	return SNew(SEvacLoadingScreen)
		.Style(&Style)
		.Picture(PlateName)
		.bBriefing(bBriefing)
		.Progress(Progress ? Progress : MakeShared<FEvacLoadingProgress>());
}

void UEvacLoadingScreen::OnPreLoadMap(const FWorldContext& Context, const FString& MapName)
{
	if (Context.OwningGameInstance != GetGameInstance())
	{
		return;
	}
	SetDestination(MapName);
	Progress->bBlind = true;
	// In the editor the game runs on the editor's own thread, which a movie must not cover.
	if (!GIsEditor && IsMoviePlayerEnabled())
	{
		FLoadingScreenAttributes Attributes;
		Attributes.bAutoCompleteWhenLoadingCompletes = true;
		Attributes.bMoviesAreSkippable = false;
		Attributes.MinimumLoadingScreenDisplayTime = 0.f;
		Attributes.WidgetLoadingScreen = MakeScreen();
		// Over the viewport the engine scales the screen by itself, but the movie player would use the desktop's scale.
		constexpr float SmallestScale = 0.2f;
		GetMoviePlayer()->SetViewportDPIScale(FMath::Max(GetViewportScale(MapName), SmallestScale));
		GetMoviePlayer()->SetupLoadingScreen(Attributes);
	}
	bMapLoaded = false;
}

float UEvacLoadingScreen::GetViewportScale(const FString& MapName) const
{
	FVector2D Size = FVector2D::ZeroVector;
	if (const UGameViewportClient* View = GetGameInstance()->GetGameViewportClient())
	{
		View->GetViewportSize(Size);
	}
	// On the very first load the viewport has no size yet, but the window does.
	if (Size.X < 1.0 || Size.Y < 1.0)
	{
		Size = FVector2D(GSystemResolution.ResX, GSystemResolution.ResY);
	}
	const FIntPoint Pixels(FMath::RoundToInt(Size.X), FMath::RoundToInt(Size.Y));
	const float Scale = GetDefault<UUserInterfaceSettings>()->GetDPIScaleBasedOnSize(Pixels);
	UE_LOG(LogEvac, Log, TEXT("EVAC_LOADING movie for %s: %.0f x %.0f, scale %.2f"), *MapName, Size.X, Size.Y, Scale);
	return Scale;
}

void UEvacLoadingScreen::OnSeamlessTravelStart(UWorld* World, const FString& LevelName)
{
	if (IsValid(World) && World->GetGameInstance() == GetGameInstance())
	{
		SetDestination(LevelName);
		bMapLoaded = false;
		Show();
	}
}

void UEvacLoadingScreen::OnMapLoaded(UWorld* World)
{
	if (!IsValid(World) || World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	// Seamless travel passes through an empty map first, and the screen waits for the one after it.
	const FString Map = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	if (Map != UEvacMapSettings::GetGameMap() && Map != UEvacMapSettings::GetLobbyMap() && Map != UEvacMapSettings::GetMainMenuMap())
	{
		return;
	}
	if (!Progress || bBriefing != IsGameMap(Map))
	{
		SetDestination(Map);
	}
	bMapLoaded = true;
	Waited = 0.f;
	CompiledFor = 0.f;
	ReadyFor = 0.f;
	MostCompiling = 0;
	Progress->bBlind = false;
	Progress->Target = LoadShare;
	Show();
}

void UEvacLoadingScreen::Show()
{
	UGameViewportClient* View = GetGameInstance()->GetGameViewportClient();
	if (!IsValid(View))
	{
		return;
	}
	// A blocking load removes all widgets from the viewport, so the screen has to be added again.
	Hide();
	Opacity = 1.f;
	Screen = MakeScreen();
	constexpr int32 OverEverything = 10000;
	View->AddViewportWidgetContent(Screen.ToSharedRef(), OverEverything);
	ShownOn = View;
	// The editor's own windows need the keys too, so there only a briefing that waits for the player consumes them.
	const bool bTakesKeys = !GIsEditor || ShouldWaitForPlayer();
	if (bTakesKeys && FSlateApplication::IsInitialized())
	{
		ContinueWatch = MakeShared<FEvacContinueWatch>();
		FSlateApplication::Get().RegisterInputPreProcessor(ContinueWatch, 0);
	}
	UE_LOG(LogEvac, Verbose, TEXT("Event: OnShownChanged, the loading screen is there"));
	OnShownChanged.Broadcast();
}

void UEvacLoadingScreen::Hide()
{
	if (Screen && ShownOn.IsValid())
	{
		ShownOn->RemoveViewportWidgetContent(Screen.ToSharedRef());
	}
	Screen.Reset();
	ShownOn.Reset();
	if (ContinueWatch && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(ContinueWatch);
	}
	ContinueWatch.Reset();
}

bool UEvacLoadingScreen::IsToldToContinue(const float DeltaTime)
{
	if (!ContinueWatch || !ShouldWaitForPlayer())
	{
		return true;
	}
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetGameInstance()->GetFirstGamePlayer());
	Progress->GamepadLabels = UEvacInputKeysSubsystem::GetGamepadLabels();
	Progress->bGamepad = IsValid(Input) && Input->GetCurrentInputType() == ECommonInputType::Gamepad;
	Progress->bWaiting = true;
	ContinueWatch->Ask();
	ContinueFor += DeltaTime;
	return ContinueWatch->IsPressed() || ContinueFor >= MaxContinueWait;
}

float UEvacLoadingScreen::NoteWait(const EEvacLoadingWait Wait, const float Step)
{
	ReadyFor = Wait == EEvacLoadingWait::Nothing ? ReadyFor + Step : 0.f;
	const bool bCompiling = Wait == EEvacLoadingWait::PipelineStates;
	// A normal launch compiles for less than this, s, and needs no explanation.
	constexpr float LongCompile = 4.f;
	Progress->bLongCompile = bCompiling && CompiledFor > LongCompile;
	if (!bCompiling)
	{
		Waited += Step;
		return FMath::Min(ReadyFor / FEvacLoadingReadiness::GetSettleTime(bBriefing), 1.f);
	}
	CompiledFor += Step;
	const uint32 Compiling = FShaderPipelineCache::NumPrecompilesRemaining();
	MostCompiling = FMath::Max3(MostCompiling, Compiling, 1u);
	return 1.f - static_cast<float>(Compiling) / static_cast<float>(MostCompiling);
}

void UEvacLoadingScreen::Tick(const float DeltaTime)
{
	const UWorld* World = IsValid(GetGameInstance()) ? GetGameInstance()->GetWorld() : nullptr;
	if (!Screen || !IsValid(World) || !Progress)
	{
		return;
	}
	if (!bMapLoaded)
	{
		// During seamless travel the engine reports how much of the map's package has loaded, or -1 while it is not being loaded.
		const float Percent = GetAsyncLoadPercentage(FName(*Destination));
		if (Percent > 0.f)
		{
			Progress->Target = FMath::Max(Progress->Target.load(), LoadShare * Percent / 100.f);
		}
		return;
	}
	// The first frame after the load is a long one and must not count as time when everything was ready.
	const float Step = FMath::Min(DeltaTime, FEvacLoadingProgress::LongestStep);
	const EEvacLoadingWait Wait = FEvacLoadingReadiness::GetWait(World, bBriefing);
	const float WaitShare = NoteWait(Wait, Step);
	const bool bFading = Opacity < 1.f;
	const FEvacLoadingReadiness::FMoment Now{
		.ReadyFor = ReadyFor, .Waited = Waited, .CompiledFor = CompiledFor, .bFading = bFading, .bGameMap = bBriefing
	};
	if (FEvacLoadingReadiness::ShouldStay(Now))
	{
		Progress->Target = FMath::Max(Progress->Target.load(), FMath::Lerp(LoadShare, AlmostReady, WaitShare));
		return;
	}
	Progress->bLongCompile = false;
	Progress->Target = 1.f;
	if (!bFading)
	{
		// The briefing draws its route to the end first and gets this much extra time for it after MaxWait, s.
		constexpr float RouteExtraWait = 3.f;
		if (bBriefing && Progress->GetShown() < 1.f && Waited < FEvacLoadingReadiness::MaxWait + RouteExtraWait)
		{
			return;
		}
		if (!IsToldToContinue(Step))
		{
			return;
		}
		const bool bOutOfTime = Waited >= FEvacLoadingReadiness::MaxWait || CompiledFor >= FEvacLoadingReadiness::MaxCompileWait;
		const FString Missing = bOutOfTime
			? FString::Printf(TEXT(" (the longest wait, last for %s)"), FEvacLoadingReadiness::GetName(Wait))
			: FString();
		UE_LOG(LogEvac, Display, TEXT("EVAC_LOADING %s shown after %.1f s%s, %u pipeline states still compiling"), *World->GetMapName(),
			Waited + CompiledFor, *Missing, FShaderPipelineCache::NumPrecompilesRemaining());
	}
	Opacity -= Step / ScreenFadeTime;
	Screen->SetRenderOpacity(FMath::Max(Opacity, 0.f));
	if (Opacity <= 0.f)
	{
		Hide();
		// The next load must start its line from zero, even into the same map.
		Progress.Reset();
		Destination.Reset();
		UE_LOG(LogEvac, Verbose, TEXT("Event: OnShownChanged, the loading screen is gone"));
		OnShownChanged.Broadcast();
	}
}
