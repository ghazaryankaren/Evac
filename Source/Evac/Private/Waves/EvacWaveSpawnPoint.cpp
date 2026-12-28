#include "Waves/EvacWaveSpawnPoint.h"

#include "Characters/EvacCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Components/ArrowComponent.h"
#include "Components/TextRenderComponent.h"
#include "EngineUtils.h"
#include "Evac.h"
#include "EvacPlayerController.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Waves/EvacHoldPoint.h"
#include "Waves/EvacWaveSet.h"
#include "World/EvacCharacterSubsystem.h"
#include "World/EvacMissionSubsystem.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "EvacWaves"

namespace EvacWaveSpawnPoint
{
	/** Height of a capsule's center above the floor, cm. */
	constexpr float MiddleHeight = 100.f;

	/** Search extents for projecting the point itself and the places around it onto the navmesh, cm. */
	const FVector PointReach(100.f, 100.f, 300.f);
	const FVector PlaceReach(60.f, 60.f, 200.f);

	/** Heights of the head, the torso and the feet above the floor, cm. */
	constexpr float BodyHeights[] = { 170.f, 100.f, 30.f };

	constexpr float RingStep = 250.f;

	/** Spacing of the places on a ring, in ring steps, and the minimum number of places on a ring. */
	constexpr float StepsBetweenPlaces = 1.5f;
	constexpr int32 FewestOnRing = 6;

	/** Minimum distance between two spawned enemies, cm. */
	constexpr float Apart = 130.f;

	/** The golden angle, degrees: with this turn between them, the points of a spiral never line up. */
	constexpr float GoldenAngle = 137.5f;

	/** Finds the navmesh floor at a point that a designer placed. */
	bool TryGetFloor(const UWorld* InWorld, const FVector& InLocation, FVector& OutFloor)
	{
		const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(InWorld);
		FNavLocation OnMesh;
		if (!IsValid(Navigation) || !Navigation->ProjectPointToNavigation(InLocation, OnMesh, PointReach))
		{
			return false;
		}
		OutFloor = OnMesh.Location;
		return true;
	}

	/** Whether any of the eyes would see the head, torso or feet of someone standing at Floor. */
	bool IsSeen(const UWorld* World, const TArray<FVector>& Eyes, const FVector& Floor, const FCollisionQueryParams& Params)
	{
		if (!IsValid(World))
		{
			return false;
		}
		for (const FVector& Eye : Eyes)
		{
			for (const float Height : BodyHeights)
			{
				if (!World->LineTraceTestByChannel(Eye, Floor + FVector(0.f, 0.f, Height), ECC_Visibility, Params))
				{
					return true;
				}
			}
		}
		return false;
	}

	/** Where the players look from and where they stand. The bot does not count, because it does not care where enemies spawn. */
	struct FPlayersView
	{
		/** Two per player: the camera and the character's head. */
		TArray<FVector> Eyes;

		TArray<FVector> Players;
	};

	FPlayersView GetPlayersView(const UWorld* World)
	{
		FPlayersView Seen;
		if (!IsValid(World))
		{
			return Seen;
		}
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			const AEvacPlayerController* Player = Cast<AEvacPlayerController>(It->Get());
			if (const AEvacCharacter* Survivor = IsValid(Player) ? Player->GetSurvivorCharacter() : nullptr)
			{
				FVector View;
				FRotator Look;
				Player->GetPlayerViewPoint(View, Look);
				Seen.Eyes.Add(View);
				Seen.Eyes.Add(Survivor->GetPawnViewLocation());
				Seen.Players.Add(Survivor->GetActorLocation());
			}
		}
		return Seen;
	}

	/**
	 * Returns places on the navmesh in rings around Center up to Radius, each with its visibility to the players and its distance
	 * to the nearest one. The places are not sorted.
	 */
	TArray<FEvacWaveRules::FSpot> FindSpots(const UWorld* World, const UNavigationSystemV1* Navigation, const FVector& Center,
		const float Radius)
	{
		TArray<FEvacWaveRules::FSpot> Spots;
		if (!IsValid(World) || !IsValid(Navigation))
		{
			return Spots;
		}
		const FPlayersView Seen = GetPlayersView(World);
		// Characters do not count as cover, because they move.
		FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacWaveHide), /*bInTraceComplex=*/false);
		const UEvacCharacterSubsystem* Characters = UEvacCharacterSubsystem::Get(World);
		if (IsValid(Characters))
		{
			for (const AEvacCharacter* Character : Characters->GetAll())
			{
				Params.AddIgnoredActor(Character);
			}
		}

		for (float Ring = 0.f; Ring <= Radius; Ring += RingStep)
		{
			const int32 OnRing = FMath::Max(FewestOnRing, FMath::RoundToInt(UE_TWO_PI * Ring / (RingStep * StepsBetweenPlaces)));
			const int32 Around = Ring > 0.f ? OnRing : 1;
			for (int32 Index = 0; Index < Around; ++Index)
			{
				const float Angle = UE_TWO_PI * Index / Around;
				const FVector Place = Center + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Ring;
				FNavLocation OnMesh;
				if (!Navigation->ProjectPointToNavigation(Place, OnMesh, PlaceReach))
				{
					continue;
				}
				FEvacWaveRules::FSpot& Spot = Spots.AddDefaulted_GetRef();
				Spot.Location = OnMesh.Location;
				Spot.PointDistance = FVector::Dist2D(OnMesh.Location, Center);
				Spot.PlayerDistance = TNumericLimits<float>::Max();
				for (const FVector& Player : Seen.Players)
				{
					Spot.PlayerDistance = FMath::Min(Spot.PlayerDistance, FVector::Dist2D(Player, OnMesh.Location));
				}
				Spot.bSeen = IsSeen(World, Seen.Eyes, OnMesh.Location, Params);
			}
		}
		return Spots;
	}
}

AEvacWaveSpawnPoint::AEvacWaveSpawnPoint()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

#if WITH_EDITORONLY_DATA
	// Large enough for designers to see from across the level.
	constexpr float ArrowSize = 2.f;
	constexpr float LabelHeight = 220.f;
	constexpr float LabelSize = 40.f;
	Arrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	if (IsValid(Arrow))
	{
		Arrow->SetupAttachment(Root);
		Arrow->ArrowColor = FColor(255, 80, 40);
		Arrow->ArrowSize = ArrowSize;
	}
	Label = CreateEditorOnlyDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	if (IsValid(Label))
	{
		Label->SetupAttachment(Root);
		Label->SetRelativeLocation(FVector(0.f, 0.f, LabelHeight));
		Label->SetHorizontalAlignment(EHTA_Center);
		Label->SetWorldSize(LabelSize);
		Label->SetTextRenderColor(FColor(255, 120, 60));
		Label->SetHiddenInGame(true);
		Label->bIsEditorOnly = true;
	}
#endif
}

FText AEvacWaveSpawnPoint::GetDirectionText() const
{
	return DirectionText.IsEmpty() ? FText::FromName(Direction) : DirectionText;
}

void AEvacWaveSpawnPoint::BeginPlay()
{
	Super::BeginPlay();
	if (UEvacMissionSubsystem* Registry = UEvacMissionSubsystem::Get(this))
	{
		Registry->Register(this);
	}
}

void AEvacWaveSpawnPoint::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UEvacMissionSubsystem* Registry = UEvacMissionSubsystem::Get(this))
	{
		Registry->Unregister(this);
	}
	Super::EndPlay(EndPlayReason);
}

FTransform AEvacWaveSpawnPoint::GetSpawnTransform(const int32 Index) const
{
	FVector Location = GetActorLocation();
	if (Index > 0)
	{
		// A sunflower spiral: each next enemy is a little farther out and turned by the golden angle, so no two overlap.
		const float Angle = FMath::DegreesToRadians(EvacWaveSpawnPoint::GoldenAngle * Index);
		const float Distance = SpreadRadius * FMath::Sqrt(static_cast<float>(Index));
		Location += FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Distance;
	}
	FVector Floor;
	if (EvacWaveSpawnPoint::TryGetFloor(GetWorld(), Location, Floor))
	{
		Location = Floor + FVector(0.f, 0.f, EvacWaveSpawnPoint::MiddleHeight);
	}
	return FTransform(GetActorRotation(), Location);
}

TArray<FTransform> AEvacWaveSpawnPoint::FindSpawnTransforms(const int32 Count, const FVector& Goal) const
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AEvacWaveSpawnPoint::FindSpawnTransforms);
	TArray<FTransform> Places;
	if (HideRadius > 0.f)
	{
		Places = FindPlacesWithWay(Count, Goal);
		if (Places.Num() < Count)
		{
			UE_LOG(LogEvac, Warning,
				TEXT("%s: only %d places of %d with a way to %s within %.0f cm, the other enemies come out at the point itself"),
				*GetName(), Places.Num(), Count, *Goal.ToCompactString(), HideRadius);
		}
	}
	while (Places.Num() < Count)
	{
		Places.Add(GetSpawnTransform(Places.Num()));
	}
	return Places;
}

TArray<FTransform> AEvacWaveSpawnPoint::FindPlacesWithWay(const int32 Count, const FVector& Goal) const
{
	TArray<FTransform> Places;
	UWorld* World = GetWorld();
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	const ANavigationData* Data = IsValid(Navigation) ? Navigation->GetDefaultNavDataInstance() : nullptr;
	FVector Floor;
	if (!IsValid(Data) || !EvacWaveSpawnPoint::TryGetFloor(World, GetActorLocation(), Floor))
	{
		return Places;
	}
	// The long path to the goal is searched once, from the spawn point. Each place then only needs a short path to that point. A search
	// that finds no path visits thousands of polygons, and each of the ninety places would pay for it.
	if (!Navigation->TestPathSync(FPathFindingQuery(this, *Data, Floor, Goal)))
	{
		return Places;
	}
	TArray<FEvacWaveRules::FSpot> Spots = EvacWaveSpawnPoint::FindSpots(World, Navigation, GetActorLocation(), HideRadius);
	FEvacWaveRules::SortSpots(Spots, MinPlayerDistance);
	for (const FEvacWaveRules::FSpot& Spot : Spots)
	{
		if (Places.Num() >= Count)
		{
			break;
		}
		const FVector Middle = Spot.Location + FVector(0.f, 0.f, EvacWaveSpawnPoint::MiddleHeight);
		const bool bTaken = Places.ContainsByPredicate([&Middle](const FTransform& Other)
		{
			return FVector::Dist2D(Other.GetLocation(), Middle) < EvacWaveSpawnPoint::Apart;
		});
		// A yard with no way out is no good either.
		if (bTaken || !Navigation->TestPathSync(FPathFindingQuery(this, *Data, Spot.Location, Floor)))
		{
			continue;
		}
		UE_LOG(LogEvac, Log, TEXT("EVAC_WAVE_SPOT %s %s: %s, %.0f cm from the nearest player, %.0f from the point"),
			*GetName(), *Direction.ToString(), Spot.bSeen ? TEXT("seen") : TEXT("hidden"), Spot.PlayerDistance, Spot.PointDistance);
		Places.Emplace((Goal - Spot.Location).GetSafeNormal2D().ToOrientationQuat(), Middle);
	}
	return Places;
}

#if WITH_EDITOR
void AEvacWaveSpawnPoint::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshPreview();
}

void AEvacWaveSpawnPoint::RefreshPreview()
{
	if (!IsValid(Label))
	{
		return;
	}
	int32 Points = 0;
	for (TActorIterator<AEvacWaveSpawnPoint> It(GetWorld()); It; ++It)
	{
		Points += It->GetDirection() == Direction ? 1 : 0;
	}
	int32 Waves = 0;
	int32 Enemies = 0;
	for (TActorIterator<AEvacHoldPoint> It(GetWorld()); It; ++It)
	{
		if (const UEvacWaveSet* Set = It->GetWaveSet())
		{
			for (const FEvacWave& Wave : Set->Waves)
			{
				if (Wave.Direction == Direction)
				{
					++Waves;
					Enemies += FEvacWaveRules::CountEnemies(Wave);
				}
			}
		}
	}
	Label->SetText(FText::Format(
		LOCTEXT("Preview",
			"{0}\n{1} {1}|plural(one=wave,other=waves), {2} {2}|plural(one=enemy,other=enemies), {3} {3}|plural(one=point,other=points)"),
		// Pass numbers, not texts: the plural forms need the values.
		GetDirectionText(), Waves, Enemies, FMath::Max(Points, 1)));
}

EDataValidationResult AEvacWaveSpawnPoint::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	const UNavigationSystemV1* Navigation = IsValid(GetWorld()) ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()) : nullptr;
	FNavLocation OnMesh;
	if (IsValid(Navigation)
		&& IsValid(Navigation->GetDefaultNavDataInstance())
		&& !Navigation->ProjectPointToNavigation(GetActorLocation(), OnMesh, EvacWaveSpawnPoint::PointReach))
	{
		Context.AddError(FText::Format(
			LOCTEXT("OffNavigation", "Spawn point {0} ({1}) is off the navigation mesh: its enemies could not walk."),
			FText::FromString(GetActorNameOrLabel()), GetDirectionText()));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
