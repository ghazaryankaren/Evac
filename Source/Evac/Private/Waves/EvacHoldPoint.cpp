#include "Waves/EvacHoldPoint.h"

#include "AbilitySystemComponent.h"
#include "AI/EvacAIController.h"
#include "AI/EvacEnemyDefinition.h"
#include "Characters/EvacEnemyCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Evac.h"
#include "EvacGameMode.h"
#include "EvacGameplayTags.h"
#include "EvacGameState.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionDefinition.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TimerManager.h"
#include "Waves/EvacGameplayAbility_SignalSmoke.h"
#include "Waves/EvacHelicopter.h"
#include "Waves/EvacSignalSmoke.h"
#include "Waves/EvacSignalSmokeDefinition.h"
#include "Waves/EvacWaveSet.h"
#include "Waves/EvacWaveSpawnPoint.h"
#include "World/EvacMissionSubsystem.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "EvacWaves"

namespace EvacHoldPoint
{
	/** A timer does not run with a delay of 0. Minimum delays of a wave's warning and of the wave after it, s. */
	constexpr float SoonestWarning = 0.01f;
	constexpr float SoonestWave = 0.02f;

	constexpr float PadCheckInterval = 0.25f;
	constexpr float EvacuationCheckInterval = 0.25f;

	/** Time from the last survivor boarding to the lift-off, s. */
	constexpr float LiftOffDelay = 1.f;

	/** Height above the landing spot where a thrown can comes down, and where a can without a thrower is dropped, cm. */
	constexpr float CanLandingHeight = 6.f;
	constexpr float CanDropHeight = 20.f;

	/** Null on a map without a helicopter. */
	const AEvacHelicopter* FindHelicopter(const UObject* WorldContext)
	{
		const UEvacMissionSubsystem* Mission = UEvacMissionSubsystem::Get(WorldContext);
		return IsValid(Mission) ? Mission->GetHelicopter() : nullptr;
	}

	/** 0 on a map without a helicopter. */
	float GetApproachSeconds(const UObject* WorldContext)
	{
		const AEvacHelicopter* Helicopter = FindHelicopter(WorldContext);
		return IsValid(Helicopter) ? Helicopter->GetApproachSeconds() : 0.f;
	}
}

bool FEvacHoldRules::IsLandingCertain(const float SecondsLeft, const float ApproachSeconds)
{
	return SecondsLeft <= ApproachSeconds;
}

bool FEvacHoldRules::ShouldClockRun(const bool bHeld, const float SecondsLeft, const float ApproachSeconds)
{
	return bHeld || IsLandingCertain(SecondsLeft, ApproachSeconds);
}

AEvacHoldPoint::AEvacHoldPoint()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	NetDormancy = DORM_Initial;

	// Only for measuring and as a visual aid for designers: nothing collides with it.
	constexpr float DefaultRadius = 2000.f;
	constexpr float RadioHeight = 100.f;
	Area = CreateDefaultSubobject<USphereComponent>(TEXT("Area"));
	Area->SetSphereRadius(DefaultRadius);
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->ShapeColor = FColor(60, 200, 255);
	RootComponent = Area;

	Radio = CreateDefaultSubobject<UEvacInteractableComponent>(TEXT("Radio"));
	Radio->SetupAttachment(Area);
	Radio->SetRelativeLocation(FVector(0.f, 0.f, RadioHeight));
}

void AEvacHoldPoint::BeginPlay()
{
	Super::BeginPlay();
	// Every machine shows the prompt from the same data; the server handles the call.
	Radio->SetDefinition(RadioInteraction);
	if (HasAuthority())
	{
		Radio->OnInteractionCompleted.AddDynamic(this, &AEvacHoldPoint::OnRadioUsed);
		if (UEvacMissionSubsystem* Mission = UEvacMissionSubsystem::Get(this))
		{
			Mission->OnSurvivorsReturn.AddUObject(this, &AEvacHoldPoint::OnSurvivorsReturn);
		}
	}
}

void AEvacHoldPoint::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UEvacMissionSubsystem* Mission = UEvacMissionSubsystem::Get(this))
	{
		Mission->OnSurvivorsReturn.RemoveAll(this);
	}
	ClearHoldTimers();
	GetWorldTimerManager().ClearTimer(EvacuationTimerHandle);
	Super::EndPlay(EndPlayReason);
}

void AEvacHoldPoint::ClearHoldTimers()
{
	FTimerManager& TimerManager = GetWorldTimerManager();
	TimerManager.ClearTimer(ThrowTimerHandle);
	TimerManager.ClearTimer(PadCheckTimerHandle);
	TimerManager.ClearTimer(SpawnQueueTimerHandle);
	for (FTimerHandle& TimerHandle : ScheduleTimerHandles)
	{
		TimerManager.ClearTimer(TimerHandle);
	}
	ScheduleTimerHandles.Reset();
}

void AEvacHoldPoint::OnRadioUsed(AEvacSurvivorCharacter* Caller)
{
	if (!bStarted && IsValid(WaveSet) && IsValid(SignalSmoke))
	{
		const float Delay = FMath::Max(SignalSmoke->ThrowDelay, EvacHoldPoint::SoonestWarning);
		const TWeakObjectPtr<AEvacSurvivorCharacter> WeakCaller = Caller;
		const FTimerDelegate ThrowDelegate = FTimerDelegate::CreateWeakLambda(this, [this, WeakCaller]()
		{
			ThrowSignalSmoke(WeakCaller.Get());
		});
		GetWorldTimerManager().SetTimer(ThrowTimerHandle, ThrowDelegate, Delay, /*InbLoop=*/false);
	}
	StartHold();
}

FVector AEvacHoldPoint::GetSmokeSpot() const
{
	const AEvacHelicopter* Helicopter = EvacHoldPoint::FindHelicopter(this);
	return IsValid(Helicopter) ? Helicopter->GetLandingLocation() : GetActorLocation();
}

void AEvacHoldPoint::ThrowSignalSmoke(AEvacSurvivorCharacter* Caller)
{
	const bool bCanThrow = IsValid(Caller) && !Caller->IsDead() && !Caller->IsInVehicle();
	UAbilitySystemComponent* Abilities = bCanThrow ? Caller->GetAbilitySystemComponent() : nullptr;
	if (IsValid(Abilities))
	{
		FGameplayAbilitySpec Throw(UEvacGameplayAbility_SignalSmoke::StaticClass(), /*InLevel=*/1, INDEX_NONE, this);
		if (Abilities->GiveAbilityAndActivateOnce(Throw).IsValid())
		{
			return;
		}
	}
	// Nobody can throw it: the caller fell, left or is still getting up. The pad is marked all the same.
	DropSignalSmoke();
}

void AEvacHoldPoint::DropSignalSmoke()
{
	SpawnSignalSmoke(GetSmokeSpot() + FVector(0.f, 0.f, EvacHoldPoint::CanDropHeight), nullptr);
}

void AEvacHoldPoint::SpawnSignalSmoke(const FVector& From, AEvacSurvivorCharacter* Thrower)
{
	// A thrower's ability also ends when the map is torn down.
	if (!HasAuthority() || !IsValid(SignalSmoke) || GetWorld()->bIsTearingDown)
	{
		return;
	}
	FVector Velocity = FVector::ZeroVector;
	if (IsValid(Thrower))
	{
		const FVector Landing = GetSmokeSpot() + FVector(0.f, 0.f, EvacHoldPoint::CanLandingHeight);
		Velocity = FEvacSignalSmokePhase::GetThrowVelocity(From, Landing, SignalSmoke->FlightSeconds, GetWorld()->GetGravityZ());
	}
	// The can flies on its side.
	constexpr float CanRoll = 90.f;
	const FTransform SpawnTransform(FRotator(0.f, Velocity.Rotation().Yaw, CanRoll), From);
	if (AEvacSignalSmoke* Can = GetWorld()->SpawnActorDeferred<AEvacSignalSmoke>(AEvacSignalSmoke::StaticClass(), SpawnTransform,
			Thrower, Thrower, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Can->Launch(SignalSmoke, Velocity);
		Can->FinishSpawning(SpawnTransform);
		SmokeCan = Can;
	}
	else
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: the smoke can %s could not be spawned at %s, the pad is not marked"),
			*GetName(), *SignalSmoke->GetName(), *From.ToCompactString());
	}
}

void AEvacHoldPoint::StartHold()
{
	if (!HasAuthority() || bStarted)
	{
		return;
	}
	if (!IsValid(WaveSet))
	{
		UE_LOG(LogEvac, Error, TEXT("%s: no wave set, the radio call brings neither waves nor the helicopter"), *GetName());
		return;
	}
	bStarted = true;
	UE_LOG(LogEvac, Log, TEXT("%s: the hold begins, %d waves in %.0f s"), *GetName(), WaveSet->Waves.Num(), WaveSet->HoldDuration);
	Radio->SetInteractionEnabled(false);
	if (AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>())
	{
		GameState->StartHoldTimer(WaveSet->HoldDuration);
		GameState->ReportObjectiveEvent(UE::Evac::GameplayTags::Objective_HelicopterCalled);
	}

	// Schedule everything at once: a warning before each wave, the wave itself, and the end.
	FTimerManager& TimerManager = GetWorldTimerManager();
	for (int32 Index = 0; Index < WaveSet->Waves.Num(); ++Index)
	{
		const FEvacWave& Wave = WaveSet->Waves[Index];
		if (Wave.StartTime >= WaveSet->HoldDuration)
		{
			continue;
		}
		FTimerHandle& WarningTimerHandle = ScheduleTimerHandles.AddDefaulted_GetRef();
		TimerManager.SetTimer(WarningTimerHandle, FTimerDelegate::CreateUObject(this, &AEvacHoldPoint::WarnWave, Index),
			FMath::Max(Wave.StartTime - Wave.WarningTime, EvacHoldPoint::SoonestWarning), /*InbLoop=*/false);
		FTimerHandle& SpawnTimerHandle = ScheduleTimerHandles.AddDefaulted_GetRef();
		TimerManager.SetTimer(SpawnTimerHandle, FTimerDelegate::CreateUObject(this, &AEvacHoldPoint::SpawnWave, Index),
			FMath::Max(Wave.StartTime, EvacHoldPoint::SoonestWave), /*InbLoop=*/false);
	}
	FTimerHandle& EndTimerHandle = ScheduleTimerHandles.AddDefaulted_GetRef();
	TimerManager.SetTimer(EndTimerHandle, this, &AEvacHoldPoint::EndHold, WaveSet->HoldDuration, /*InbLoop=*/false);
	TimerManager.SetTimer(PadCheckTimerHandle, this, &AEvacHoldPoint::CheckPad, EvacHoldPoint::PadCheckInterval, /*InbLoop=*/true);
}

bool AEvacHoldPoint::IsHeld() const
{
	for (const AEvacSurvivorCharacter* Survivor : AEvacSurvivorCharacter::FindAll(GetWorld()))
	{
		const bool bOnPad = FVector::Dist2D(Survivor->GetActorLocation(), GetActorLocation()) <= Area->GetScaledSphereRadius();
		if (bOnPad && !Survivor->IsDead())
		{
			return true;
		}
	}
	return false;
}

void AEvacHoldPoint::CheckPad()
{
	AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>();
	if (!IsValid(GameState))
	{
		return;
	}
	const float ApproachSeconds = EvacHoldPoint::GetApproachSeconds(this);
	const bool bPause = !FEvacHoldRules::ShouldClockRun(IsHeld(), GameState->GetHoldSecondsLeft(), ApproachSeconds);
	if (bPause == GameState->IsHoldPaused())
	{
		return;
	}
	GameState->SetHoldPaused(bPause);
	FTimerManager& TimerManager = GetWorldTimerManager();
	for (const FTimerHandle& TimerHandle : ScheduleTimerHandles)
	{
		if (bPause)
		{
			TimerManager.PauseTimer(TimerHandle);
		}
		else
		{
			TimerManager.UnPauseTimer(TimerHandle);
		}
	}
}

void AEvacHoldPoint::OnSurvivorsReturn()
{
	const AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>();
	const bool bHoldRuns = IsValid(GameState) && GameState->IsHoldRunning();
	if (bHoldRuns && !FEvacHoldRules::IsLandingCertain(GameState->GetHoldSecondsLeft(), EvacHoldPoint::GetApproachSeconds(this)))
	{
		LoseHold();
	}
}

void AEvacHoldPoint::LoseHold()
{
	AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>();
	if (!IsValid(GameState))
	{
		return;
	}
	UE_LOG(LogEvac, Log, TEXT("%s: the hold is lost %.0f s before the helicopter"), *GetName(), GameState->GetHoldSecondsLeft());
	ClearHoldTimers();
	SpawnQueue.Reset();
	for (const TWeakObjectPtr<AEvacEnemyCharacter>& Enemy : WaveEnemies)
	{
		// The dead stay where they fell, as everywhere else after a return to the checkpoint.
		if (Enemy.IsValid() && !Enemy->IsDead())
		{
			Enemy->Destroy();
		}
	}
	WaveEnemies.Reset();
	if (SmokeCan.IsValid())
	{
		SmokeCan->Destroy();
	}
	bStarted = false;
	Radio->SetInteractionEnabled(true);
	// The objective goes first, because the HUD shows it as soon as the phase changes.
	GameState->ReopenObjective(UE::Evac::GameplayTags::Objective_HelicopterCalled);
	GameState->LoseHold();
}

void AEvacHoldPoint::WarnWave(const int32 Index)
{
	const FEvacWave& Wave = WaveSet->Waves[Index];
	const TArray<AEvacWaveSpawnPoint*> Points = FindSpawnPoints(Wave.Direction);
	const FText Direction = Points.IsEmpty() ? FText::FromName(Wave.Direction) : Points[0]->GetDirectionText();
	if (AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>())
	{
		// The warning comes WarningTime ahead, or right at the radio call if the wave comes sooner.
		GameState->AnnounceWave(Direction, FMath::Min(Wave.WarningTime, Wave.StartTime));
	}
}

TArray<AEvacWaveSpawnPoint*> AEvacHoldPoint::FindSpawnPoints(const FName Direction) const
{
	const UEvacMissionSubsystem* Mission = UEvacMissionSubsystem::Get(this);
	if (!IsValid(Mission))
	{
		return TArray<AEvacWaveSpawnPoint*>();
	}
	return Mission->GetWaveSpawnPoints().FilterByPredicate([Direction](const AEvacWaveSpawnPoint* Point)
	{
		return Point->GetDirection() == Direction;
	});
}

AEvacSurvivorCharacter* AEvacHoldPoint::FindNearestSurvivor() const
{
	AEvacSurvivorCharacter* NearestSurvivor = nullptr;
	float Nearest = TNumericLimits<float>::Max();
	for (AEvacSurvivorCharacter* Survivor : AEvacSurvivorCharacter::FindAll(GetWorld()))
	{
		const float Distance = FVector::DistSquared(Survivor->GetActorLocation(), GetActorLocation());
		if (!Survivor->IsDead() && Distance < Nearest)
		{
			Nearest = Distance;
			NearestSurvivor = Survivor;
		}
	}
	return NearestSurvivor;
}

void AEvacHoldPoint::SpawnWave(const int32 Index)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AEvacHoldPoint::SpawnWave);
	const FEvacWave& Wave = WaveSet->Waves[Index];
	const TArray<AEvacWaveSpawnPoint*> Points = FindSpawnPoints(Wave.Direction);
	if (Points.IsEmpty() || !IsValid(EnemyClass))
	{
		UE_LOG(LogEvac, Error, TEXT("%s: wave %d from %s does not come, %d spawn points, enemy class %s"),
			*GetName(), Index + 1, *Wave.Direction.ToString(), Points.Num(), *GetNameSafe(EnemyClass));
		return;
	}
	AEvacSurvivorCharacter* Target = FindNearestSurvivor();

	// List the enemies one by one, so that they are dealt out to the points in turn.
	TArray<const UEvacEnemyDefinition*> Enemies;
	for (const FEvacWaveGroup& Group : Wave.Groups)
	{
		for (int32 Count = 0; IsValid(Group.Enemy) && Count < Group.Count; ++Count)
		{
			Enemies.Add(Group.Enemy);
		}
	}
	UE_LOG(LogEvac, Log, TEXT("%s: wave %d from %s, %d enemies at %d spawn points after %s"),
		*GetName(), Index + 1, *Wave.Direction.ToString(), Enemies.Num(), Points.Num(), *GetNameSafe(Target));
	// Choose the places now, because they must be out of sight from where the players currently are.
	const FVector Goal = IsValid(Target) ? Target->GetActorLocation() : GetActorLocation();
	const TArray<int32> Shares = FEvacWaveRules::SplitAcrossPoints(Enemies.Num(), Points.Num());
	TArray<TArray<FTransform>> Places;
	for (int32 PointIndex = 0; PointIndex < Points.Num(); ++PointIndex)
	{
		Places.Add(Points[PointIndex]->FindSpawnTransforms(Shares[PointIndex], Goal));
	}
	const bool bQueueRuns = !SpawnQueue.IsEmpty();
	for (int32 EnemyIndex = 0; EnemyIndex < Enemies.Num(); ++EnemyIndex)
	{
		const FTransform Spot = Places[EnemyIndex % Points.Num()][EnemyIndex / Points.Num()];
		SpawnQueue.Add({ Enemies[EnemyIndex], Spot, Target, Index });
	}
	if (!bQueueRuns)
	{
		SpawnNextEnemy();
	}
}

void AEvacHoldPoint::SpawnNextEnemy()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AEvacHoldPoint::SpawnNextEnemy);
	if (SpawnQueue.IsEmpty())
	{
		return;
	}
	const FQueuedEnemy Next = SpawnQueue[0];
	SpawnQueue.RemoveAt(0);
	SpawnEnemy(Next);
	if (!SpawnQueue.IsEmpty())
	{
		SpawnQueueTimerHandle = GetWorldTimerManager().SetTimerForNextTick(this, &AEvacHoldPoint::SpawnNextEnemy);
	}
}

void AEvacHoldPoint::SpawnEnemy(const FQueuedEnemy& Queued)
{
	const UEvacEnemyDefinition* Enemy = Queued.Enemy.Get();
	AEvacSurvivorCharacter* Target = Queued.Target.Get();
	const FTransform& Spot = Queued.Spot;
	FActorSpawnParameters SpawnParams;
	SpawnParams.bDeferConstruction = true;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AEvacEnemyCharacter* Character = GetWorld()->SpawnActor<AEvacEnemyCharacter>(EnemyClass, Spot, SpawnParams);
	if (!IsValid(Character))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: an enemy of wave %d, %s, could not be spawned at %s"),
			*GetName(), Queued.WaveIndex + 1, *GetNameSafe(Enemy), *Spot.GetLocation().ToCompactString());
		return;
	}
	// Must be set before BeginPlay, which takes the look and the weapon from the type.
	Character->SetEnemyDefinition(Enemy);
	Character->FinishSpawning(Spot);
	WaveEnemies.Add(Character);
	if (AEvacAIController* Controller = Cast<AEvacAIController>(Character->GetController()))
	{
		// With everyone down there is no target. The enemy then searches the pad, or it would patrol where it came in.
		const bool bHasTarget = IsValid(Target) && !Target->IsDead();
		Controller->HearAlarm(bHasTarget ? Target : nullptr, bHasTarget ? Target->GetActorLocation() : GetActorLocation());
	}
}

void AEvacHoldPoint::EndHold()
{
	GetWorldTimerManager().ClearTimer(PadCheckTimerHandle);
	if (AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>())
	{
		// The helicopter is on the pad now and waits as long as it takes.
		GameState->FinishHold(GetActorLocation(), Area->GetScaledSphereRadius());
	}
	GetWorldTimerManager().SetTimer(EvacuationTimerHandle, this, &AEvacHoldPoint::CheckEvacuation,
		EvacHoldPoint::EvacuationCheckInterval, /*InbLoop=*/true);
}

bool AEvacHoldPoint::IsEveryoneAboard(const AEvacHelicopter* Helicopter) const
{
	const AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>();
	if (!IsValid(GameState))
	{
		return false;
	}
	const TArray<AEvacSurvivorCharacter*> Survivors = AEvacSurvivorCharacter::FindAll(GetWorld());
	for (const AEvacSurvivorCharacter* Survivor : Survivors)
	{
		const bool bInZone = !Survivor->IsDead() && GameState->IsInLandingZone(Survivor->GetActorLocation());
		const bool bAboard = IsValid(Helicopter) ? Survivor->GetCurrentVehicle() == Helicopter : bInZone;
		if (!bAboard)
		{
			return false;
		}
	}
	return !Survivors.IsEmpty();
}

void AEvacHoldPoint::CheckEvacuation()
{
	AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>();
	AEvacGameMode* GameMode = GetWorld()->GetAuthGameMode<AEvacGameMode>();
	if (!IsValid(GameState) || !IsValid(GameMode))
	{
		return;
	}
	const AEvacHelicopter* Helicopter = EvacHoldPoint::FindHelicopter(this);
	if (!IsEveryoneAboard(Helicopter))
	{
		return;
	}
	UE_LOG(LogEvac, Log, TEXT("%s: every survivor is aboard (%s)"), *GetName(), *GetNameSafe(Helicopter));
	GetWorldTimerManager().ClearTimer(EvacuationTimerHandle);
	if (!IsValid(Helicopter))
	{
		GameMode->EndMatch();
		return;
	}
	GameState->StartDeparture(EvacHoldPoint::LiftOffDelay);
	GetWorldTimerManager().SetTimer(EvacuationTimerHandle, FTimerDelegate::CreateUObject(GameMode, &AEvacGameMode::EndMatch),
		EvacHoldPoint::LiftOffDelay + Helicopter->GetDepartureSeconds(), /*InbLoop=*/false);
}

#if WITH_EDITOR
EDataValidationResult AEvacHoldPoint::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (!IsValid(WaveSet))
	{
		Context.AddError(FText::Format(LOCTEXT("NoWaveSet", "Hold point {0} has no wave set."), FText::FromString(GetActorNameOrLabel())));
		return EDataValidationResult::Invalid;
	}
	if (!IsValid(EnemyClass))
	{
		Context.AddError(FText::Format(LOCTEXT("NoEnemyClass", "Hold point {0} has no enemy character class."),
			FText::FromString(GetActorNameOrLabel())));
		Result = EDataValidationResult::Invalid;
	}
	if (!IsValid(RadioInteraction))
	{
		Context.AddError(FText::Format(
			LOCTEXT("NoRadioInteraction", "Hold point {0} has no radio interaction, nobody could call the helicopter."),
			FText::FromString(GetActorNameOrLabel())));
		Result = EDataValidationResult::Invalid;
	}
	TSet<FName> Directions;
	// Not only in active levels: the validation commandlet loads the map without starting its world.
	const EActorIteratorFlags Anywhere = EActorIteratorFlags::SkipPendingKill;
	for (TActorIterator<AEvacWaveSpawnPoint> It(GetWorld(), AEvacWaveSpawnPoint::StaticClass(), Anywhere); It; ++It)
	{
		Directions.Add(It->GetDirection());
	}
	for (int32 Index = 0; Index < WaveSet->Waves.Num(); ++Index)
	{
		const FName Direction = WaveSet->Waves[Index].Direction;
		if (!Direction.IsNone() && !Directions.Contains(Direction))
		{
			Context.AddError(FText::Format(
				LOCTEXT("NoSpawnPoint", "Wave {0} comes from {1}, but no spawn point on the map has that direction."),
				FText::AsNumber(Index + 1), FText::FromName(Direction)));
			Result = EDataValidationResult::Invalid;
		}
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
