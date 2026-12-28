#include "Watch/EvacBotWatchSubsystem.h"

#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EvacDebug.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Navigation/PathFollowingComponent.h"
#include "Stands/EvacStandSubsystem.h"
#include "VisualLogger/VisualLoggerTypes.h"

namespace EvacBotWatch
{
	static TAutoConsoleVariable<int32> CVarBotWatch(TEXT("Evac.Debug.BotWatch"), 1,
		TEXT("Logs EVAC_STUCK_WATCH and EVAC_RIDE_WATCH when the bot is held: 1 on, 0 off."));

	/** Delay between checks of the bot, s. */
	constexpr double LookInterval = 0.25;

	/** A bot that has moved less than this is standing still, cm. */
	constexpr double StillDistance = 5.0;

	/**
	 * How long the bot stands still, or only one of the bot and its player has been in a vehicle, before anything is logged,
	 * and the delay between two lines, s.
	 */
	constexpr double StillPatience = 2.0;
	constexpr double RidePatience = 3.0;
	constexpr double LogInterval = 1.0;

	/** How far the capsule is swept toward the next point of the path, cm. */
	constexpr float SweepLength = 10.f;

	/** The category that AEvacAIController adds to its snapshot, and the keys that the watch reads from it. */
	const TCHAR* const GameCategory = TEXT("Evac");
	const TCHAR* const RoleKey = TEXT("Role");
	const TCHAR* const DeadKey = TEXT("Dead");
	const TCHAR* const InVehicleKey = TEXT("In vehicle");
	const TCHAR* const LeaderInVehicleKey = TEXT("Leader in vehicle");

#if ENABLE_VISUAL_LOG
	static const FVisualLogStatusCategory* FindCategory(const FVisualLogEntry& Snapshot, const TCHAR* Name)
	{
		return Snapshot.Status.FindByPredicate([Name](const FVisualLogStatusCategory& Category)
		{
			return Category.Category == Name;
		});
	}

	/** Returns the value of that key in the game's category of the snapshot, empty if there is none. */
	static FString FindValue(const FVisualLogEntry& Snapshot, const TCHAR* Key)
	{
		if (const FVisualLogStatusCategory* Category = FindCategory(Snapshot, GameCategory))
		{
			FString Name;
			FString Value;
			for (int32 Index = 0; Category->GetDesc(Index, Name, Value); ++Index)
			{
				if (Name == Key)
				{
					return Value;
				}
			}
		}
		return FString();
	}

	/** Returns the game's category of the snapshot as one line: "key value, key value". */
	static FString DescribeGameState(const FVisualLogEntry& Snapshot)
	{
		TArray<FString> Parts;
		if (const FVisualLogStatusCategory* Category = FindCategory(Snapshot, GameCategory))
		{
			FString Name;
			FString Value;
			for (int32 Index = 0; Category->GetDesc(Index, Name, Value); ++Index)
			{
				Parts.Add(Name + TEXT(" ") + Value);
			}
		}
		return FString::Join(Parts, TEXT(", "));
	}
#endif

	static FString ListBlockingOverlaps(const TArray<FOverlapResult>& Overlaps)
	{
		FString List;
		for (const FOverlapResult& Overlap : Overlaps)
		{
			if (Overlap.bBlockingHit && IsValid(Overlap.GetComponent()))
			{
				List += FString::Printf(TEXT("%s%s.%s"), List.IsEmpty() ? TEXT("") : TEXT(", "),
					*GetNameSafe(Overlap.GetActor()), *Overlap.GetComponent()->GetName());
			}
		}
		return List;
	}
}

UEvacBotWatchSubsystem* UEvacBotWatchSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = IsValid(GEngine) ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!IsValid(World))
	{
		return nullptr;
	}
	return UWorld::GetSubsystem<UEvacBotWatchSubsystem>(World);
}

bool UEvacBotWatchSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	// The watch reads the controller's Visual Logger snapshot, which does not exist in builds without the Visual Logger.
	const bool bStandCanRun = GIsEditor || UEvacStandSubsystem::IsStandRun();
	return ENABLE_VISUAL_LOG && bStandCanRun && Super::ShouldCreateSubsystem(Outer);
}

void UEvacBotWatchSubsystem::Deinitialize()
{
	for (const TPair<TWeakObjectPtr<AAIController>, FWatch>& Pair : Watches)
	{
		if (UPathFollowingComponent* Path = Pair.Value.Path.Get())
		{
			Path->OnRequestFinished.Remove(Pair.Value.FinishedHandle);
		}
	}
	Watches.Reset();
	Super::Deinitialize();
}

bool UEvacBotWatchSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UEvacBotWatchSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UEvacBotWatchSubsystem, STATGROUP_Tickables);
}

void UEvacBotWatchSubsystem::Tick(const float DeltaTime)
{
	Super::Tick(DeltaTime);
#if ENABLE_VISUAL_LOG
	UWorld* World = GetWorld();
	if (!IsValid(World) || World->GetNetMode() == NM_Client || EvacBotWatch::CVarBotWatch.GetValueOnGameThread() == 0)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (Now < NextLook)
	{
		return;
	}
	NextLook = Now + EvacBotWatch::LookInterval;
	const FGenericTeamId Team = FindPlayersTeam();
	if (Team == FGenericTeamId::NoTeam)
	{
		return;
	}
	// The bot is the AI on the players' side; enemies are not watched.
	for (TActorIterator<AAIController> It(World); It; ++It)
	{
		if (It->GetGenericTeamId() == Team && IsValid(Cast<ACharacter>(It->GetPawn())))
		{
			WatchBot(*It, Watches.FindOrAdd(*It), Now);
		}
	}
	for (TMap<TWeakObjectPtr<AAIController>, FWatch>::TIterator It = Watches.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			It.RemoveCurrent();
		}
	}
#endif
}

FGenericTeamId UEvacBotWatchSubsystem::FindPlayersTeam()
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Player = It->Get();
		const FGenericTeamId Team = FGenericTeamId::GetTeamIdentifier(IsValid(Player) ? Player->GetPawn() : nullptr);
		if (Team != FGenericTeamId::NoTeam)
		{
			PlayersTeam = Team;
			break;
		}
	}
	return PlayersTeam;
}

#if ENABLE_VISUAL_LOG

void UEvacBotWatchSubsystem::OnMoveFinished(FAIRequestID RequestId, const FPathFollowingResult& Result,
	TWeakObjectPtr<AAIController> Controller)
{
	if (FWatch* Watch = Watches.Find(Controller))
	{
		++Watch->FinishedMoves;
	}
}

void UEvacBotWatchSubsystem::WatchBot(AAIController* Controller, FWatch& Watch, const double Now)
{
	if (!IsValid(Controller))
	{
		return;
	}
	UPathFollowingComponent* Path = Controller->GetPathFollowingComponent();
	if (IsValid(Path) && Watch.Path.Get() != Path)
	{
		Watch.Path = Path;
		Watch.FinishedHandle = Path->OnRequestFinished.AddUObject(this, &UEvacBotWatchSubsystem::OnMoveFinished,
			TWeakObjectPtr<AAIController>(Controller));
	}
	FVisualLogEntry Snapshot;
	Controller->GrabDebugSnapshot(&Snapshot);
	if (EvacBotWatch::FindValue(Snapshot, EvacBotWatch::RoleKey) != TEXT("bot"))
	{
		return;
	}
	WatchStuck(Controller, Snapshot, Watch, Now);
	WatchRide(Controller, Snapshot, Watch, Now);
	Watch.FinishedMoves = 0;
}

void UEvacBotWatchSubsystem::WatchStuck(const AAIController* Controller, const FVisualLogEntry& Snapshot, FWatch& Watch,
	const double Now) const
{
	const ACharacter* Bot = IsValid(Controller) ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
	const UPathFollowingComponent* Path = IsValid(Controller) ? Controller->GetPathFollowingComponent() : nullptr;
	const UCharacterMovementComponent* Movement = IsValid(Bot) ? Bot->GetCharacterMovement() : nullptr;
	const bool bFree = EvacBotWatch::FindValue(Snapshot, EvacBotWatch::DeadKey) == TEXT("0")
		&& EvacBotWatch::FindValue(Snapshot, EvacBotWatch::InVehicleKey) == TEXT("0");
	const bool bWantsToMove = IsValid(Path) && (Path->GetStatus() == EPathFollowingStatus::Moving || Watch.FinishedMoves > 0);
	if (!IsValid(Movement) || !bFree || !bWantsToMove)
	{
		Watch.AnchorTime = -1.0;
		Watch.LastStuckLog = -1.0;
		return;
	}
	const FVector BotAt = Bot->GetActorLocation();
	if (Watch.AnchorTime < 0.0 || Now < Watch.AnchorTime)
	{
		Watch.Anchor = BotAt;
		Watch.AnchorTime = Now;
		Watch.LastStuckLog = -1.0;
	}
	if (FVector::Dist(BotAt, Watch.Anchor) > EvacBotWatch::StillDistance)
	{
		Watch.Anchor = BotAt;
		Watch.AnchorTime = Now;
		return;
	}
	if (Now - Watch.AnchorTime < EvacBotWatch::StillPatience || Now - Watch.LastStuckLog < EvacBotWatch::LogInterval)
	{
		return;
	}
	Watch.LastStuckLog = Now;
	UE_LOG(LogEvacDebug, Display, TEXT("EVAC_STUCK_WATCH %s still %.1f s: %s | input ignored %d, moves ended since the last look %d | %s"),
		*Bot->GetName(), Now - Watch.AnchorTime, *EvacBotWatch::DescribeGameState(Snapshot), Controller->IsMoveInputIgnored() ? 1 : 0,
		Watch.FinishedMoves, *DescribeHold(Bot, Path, Movement));
}

void UEvacBotWatchSubsystem::WatchRide(const AAIController* Controller, const FVisualLogEntry& Snapshot, FWatch& Watch,
	const double Now) const
{
	const ACharacter* Bot = IsValid(Controller) ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
	const bool bAlive = EvacBotWatch::FindValue(Snapshot, EvacBotWatch::DeadKey) == TEXT("0");
	const bool bBotSits = EvacBotWatch::FindValue(Snapshot, EvacBotWatch::InVehicleKey) == TEXT("1");
	const bool bLeaderSits = EvacBotWatch::FindValue(Snapshot, EvacBotWatch::LeaderInVehicleKey) == TEXT("1");
	if (!IsValid(Bot) || !bAlive || bBotSits == bLeaderSits)
	{
		Watch.ApartSince = -1.0;
		Watch.LastRideLog = -1.0;
		return;
	}
	if (Watch.ApartSince < 0.0 || Now < Watch.ApartSince)
	{
		Watch.ApartSince = Now;
		Watch.LastRideLog = -1.0;
	}
	if (Now - Watch.ApartSince < EvacBotWatch::RidePatience || Now - Watch.LastRideLog < EvacBotWatch::LogInterval)
	{
		return;
	}
	Watch.LastRideLog = Now;
	const UPathFollowingComponent* Path = Controller->GetPathFollowingComponent();
	const UCharacterMovementComponent* Movement = Bot->GetCharacterMovement();
	UE_LOG(LogEvacDebug, Display, TEXT("EVAC_RIDE_WATCH %s %s %.1f s: %s | focus %s | path %s to %s, speed %.0f, %s | at %s"),
		*Bot->GetName(), bBotSits ? TEXT("still in") : TEXT("out"), Now - Watch.ApartSince, *EvacBotWatch::DescribeGameState(Snapshot),
		*GetNameSafe(Controller->GetFocusActor()),
		IsValid(Path) ? *Path->GetStatusDesc() : TEXT("none"),
		IsValid(Path) ? *Path->GetPathDestination().ToCompactString() : TEXT("-"),
		Bot->GetVelocity().Size2D(), IsValid(Movement) ? *Movement->GetMovementName() : TEXT("-"),
		*Bot->GetActorLocation().ToCompactString());
}

#endif

FString UEvacBotWatchSubsystem::DescribeHold(const ACharacter* Bot, const UPathFollowingComponent* Path,
	const UCharacterMovementComponent* Movement)
{
	if (!IsValid(Bot) || !IsValid(Path) || !IsValid(Movement))
	{
		return FString();
	}
	const UWorld* World = Bot->GetWorld();
	const FVector BotAt = Bot->GetActorLocation();
	const UCapsuleComponent* Capsule = Bot->GetCapsuleComponent();
	const FCollisionShape Shape = Capsule->GetCollisionShape();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacStuckWatch), /*bInTraceComplex=*/false, Bot);
	FCollisionResponseParams Responses;
	Capsule->InitSweepCollisionParams(Params, Responses);

	const FVector SegmentTarget = Path->GetCurrentTargetLocation();
	const FVector Toward = (SegmentTarget - BotAt).GetSafeNormal2D();
	FHitResult Sweep;
	const bool bBlocked = World->SweepSingleByChannel(Sweep, BotAt, BotAt + Toward * EvacBotWatch::SweepLength,
		Capsule->GetComponentQuat(), Capsule->GetCollisionObjectType(), Shape, Params, Responses);
	const FString Blocker = FString::Printf(TEXT("%s.%s"), *GetNameSafe(Sweep.GetActor()), *GetNameSafe(Sweep.GetComponent()));

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByChannel(Overlaps, BotAt, Capsule->GetComponentQuat(), Capsule->GetCollisionObjectType(), Shape, Params,
		Responses);
	const FFindFloorResult& Floor = Movement->CurrentFloor;

	return FString::Printf(
		TEXT("accel %s (%.0f), pending input %s, last input %s, velocity %.0f, %s, tick %d, active %d")
			TEXT(" | path to %s, segment target %s (%.0f cm) | floor %s walkable %d dist %.1f on %s.%s")
				TEXT(" | sweep 10 cm %s%s, start inside %d, depth %.1f, normal %s | overlaps [%s] | root motion %d/%d | at %s"),
		*Movement->GetCurrentAcceleration().ToCompactString(), Movement->GetCurrentAcceleration().Size(),
		*Bot->GetPendingMovementInputVector().ToCompactString(), *Bot->GetLastMovementInputVector().ToCompactString(),
		Bot->GetVelocity().Size(), *Movement->GetMovementName(), Movement->IsComponentTickEnabled() ? 1 : 0,
		Movement->IsActive() ? 1 : 0,
		*Path->GetPathDestination().ToCompactString(), *SegmentTarget.ToCompactString(), FVector::Dist2D(SegmentTarget, BotAt),
		Floor.bBlockingHit ? TEXT("hit") : TEXT("none"), Floor.bWalkableFloor ? 1 : 0, Floor.FloorDist,
		*GetNameSafe(Floor.HitResult.GetActor()), *GetNameSafe(Floor.HitResult.GetComponent()),
		bBlocked ? TEXT("blocked by ") : TEXT("free"), bBlocked ? *Blocker : TEXT(""),
		Sweep.bStartPenetrating ? 1 : 0, Sweep.PenetrationDepth, *Sweep.ImpactNormal.ToCompactString(),
		*EvacBotWatch::ListBlockingOverlaps(Overlaps), Bot->IsPlayingRootMotion() ? 1 : 0,
		Movement->CurrentRootMotion.HasActiveRootMotionSources() ? 1 : 0, *BotAt.ToCompactString());
}
