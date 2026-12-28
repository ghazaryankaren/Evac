#include "AI/EvacAIController.h"

#include "AbilitySystemComponent.h"
#include "AI/EvacAIDefinition.h"
#include "AI/EvacBlackboardKeys.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacEnemyCharacter.h"
#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacCombatTypes.h"
#include "Combat/EvacDamageLibrary.h"
#include "Combat/EvacHealthSet.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StateTreeAIComponent.h"
#include "Engine/World.h"
#include "Evac.h"
#include "EvacGameplayTags.h"
#include "EvacGameState.h"
#include "GameplayEffect.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationData.h"
#include "NavigationSystem.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Hearing.h"
#include "Perception/AISense_Sight.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "Perception/AISenseConfig_Sight.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "StateTree.h"
#include "TimerManager.h"
#include "VisualLogger/VisualLoggerTypes.h"

namespace
{
	/**
	 * Whether the character takes part in the fight: a player's survivor, an enemy or the bot, unless it is inside the
	 * helicopter's closed cabin. False for null and for a character without a player or AI data.
	 */
	bool IsCombatant(const AEvacCharacter* Character)
	{
		if (!IsValid(Character) || Character->IsInClosedCabin())
		{
			return false;
		}
		const AEvacSurvivorCharacter* Survivor = Cast<AEvacSurvivorCharacter>(Character);
		return (IsValid(Survivor) && Survivor->HasPlayer()) || Character->HasAIDefinition();
	}

#if ENABLE_VISUAL_LOG
	/** Returns the living enemy nearest to the bot on the ground plane, null for none. OutDistance is untouched when there is none. */
	const AEvacCharacter* FindNearestEnemy(const AEvacCharacter* InBot, float& OutDistance)
	{
		if (!IsValid(InBot))
		{
			return nullptr;
		}
		const AEvacCharacter* Nearest = nullptr;
		float NearestDistance = TNumericLimits<float>::Max();
		for (const AEvacCharacter* Enemy : AEvacEnemyCharacter::FindAll(InBot))
		{
			const float Distance = FVector::Dist2D(Enemy->GetActorLocation(), InBot->GetActorLocation());
			if (!Enemy->IsDead() && Distance < NearestDistance)
			{
				NearestDistance = Distance;
				Nearest = Enemy;
			}
		}
		if (IsValid(Nearest))
		{
			OutDistance = NearestDistance;
		}
		return Nearest;
	}
#endif
}

const FVector AEvacAIController::OwnPlaceExtent(50.f, 50.f, 250.f);

AEvacAIController::AEvacAIController(const FObjectInitializer& ObjectInitializer /*= FObjectInitializer::Get()*/)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;

	SetPerceptionComponent(*CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("Perception")));

	// Sight detects only the other team. The pawn's own team decides which one that is.
	SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("Sight"));
	SightConfig->DetectionByAffiliation.bDetectEnemies = true;
	SightConfig->DetectionByAffiliation.bDetectNeutrals = false;
	SightConfig->DetectionByAffiliation.bDetectFriendlies = false;
	GetPerceptionComponent()->ConfigureSense(*SightConfig);

	// Hearing also detects someone without a team, whose shot or blast is worth a look.
	HearingConfig = CreateDefaultSubobject<UAISenseConfig_Hearing>(TEXT("Hearing"));
	HearingConfig->DetectionByAffiliation.bDetectEnemies = true;
	HearingConfig->DetectionByAffiliation.bDetectNeutrals = true;
	HearingConfig->DetectionByAffiliation.bDetectFriendlies = false;
	GetPerceptionComponent()->ConfigureSense(*HearingConfig);
	GetPerceptionComponent()->SetDominantSense(UAISense_Sight::StaticClass());

	StateTree = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTree"));
	// The data that names the tree comes with the pawn, so the tree starts on possession.
	StateTree->SetStartLogicAutomatically(false);
}

const UEvacAIDefinition* AEvacAIController::GetAIDefinition() const
{
	const AEvacCharacter* Self = Cast<AEvacCharacter>(GetPawn());
	return IsValid(Self) ? Self->GetAIDefinition() : nullptr;
}

void AEvacAIController::StartBrain()
{
	const UEvacAIDefinition* Definition = GetAIDefinition();
	if (!IsValid(Definition))
	{
		// A character without AI data just stands still.
		return;
	}
	if (IsValid(Definition->BehaviorTree))
	{
		if (RunBehaviorTree(Definition->BehaviorTree))
		{
			UpdateBlackboard();
		}
		else
		{
			UE_LOG(LogEvac, Warning, TEXT("%s: the Behavior Tree %s of %s did not start, it only stands"), *GetNameSafe(GetPawn()),
				*GetNameSafe(Definition->BehaviorTree), *Definition->GetName());
		}
	}
	else if (IsValid(Definition->Behavior))
	{
		StateTree->SetStateTree(Definition->Behavior);
		StateTree->StartLogic();
	}
	else
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: %s names neither a StateTree nor a Behavior Tree, it only stands"), *GetNameSafe(GetPawn()),
			*Definition->GetName());
	}
}

void AEvacAIController::StopBrain(const FString& Reason)
{
	// Either the StateTree component or the Behavior Tree component, whichever tree is running.
	if (IsValid(BrainComponent))
	{
		BrainComponent->StopLogic(Reason);
	}
}

void AEvacAIController::UpdateBlackboard()
{
	if (IsValid(Blackboard))
	{
		Blackboard->SetValueAsObject(UE::Evac::Blackboard::Target, Target);
		Blackboard->SetValueAsBool(UE::Evac::Blackboard::Alerted, bAlerted);
	}
}

void AEvacAIController::SendKnowledgeEvents()
{
	const bool bHasTarget = IsValid(Target);
	const bool bTargetChanged = bHasTarget != bSentTarget;
	const bool bAlarmChanged = bAlerted != bSentAlarm;
	bSentTarget = bHasTarget;
	bSentAlarm = bAlerted;
	if (bTargetChanged)
	{
		SendTreeEvent(UE::Evac::GameplayTags::Event_AI_TargetChanged);
	}
	if (bAlarmChanged)
	{
		SendTreeEvent(UE::Evac::GameplayTags::Event_AI_AlarmChanged);
	}
}

void AEvacAIController::SendTreeEvent(const FGameplayTag& Event)
{
	if (StateTree->IsRunning())
	{
		StateTree->SendStateTreeEvent(Event);
	}
}

FString AEvacAIController::GetActiveBehavior() const
{
	FString Path;
	if (const UBehaviorTreeComponent* Tree = Cast<UBehaviorTreeComponent>(BrainComponent))
	{
		for (const UBTNode* Node = Tree->GetActiveNode(); IsValid(Node); Node = Node->GetParentNode())
		{
			Path = Node->GetNodeName() + (Path.IsEmpty() ? TEXT("") : TEXT("/")) + Path;
		}
		return Path;
	}
	// Only builds with the gameplay debugger list the active states. In others the path stays empty, which is fine: it is used
	// for diagnostic logging.
#if WITH_GAMEPLAY_DEBUGGER
	for (const FName& State : StateTree->GetActiveStateNames())
	{
		Path += (Path.IsEmpty() ? TEXT("") : TEXT("/")) + State.ToString();
	}
#endif
	return Path;
}

FGenericTeamId AEvacAIController::GetGenericTeamId() const
{
	if (const IGenericTeamAgentInterface* Agent = Cast<IGenericTeamAgentInterface>(GetPawn()))
	{
		return Agent->GetGenericTeamId();
	}
	return Super::GetGenericTeamId();
}

#if ENABLE_VISUAL_LOG

void AEvacAIController::GrabDebugSnapshot(FVisualLogEntry* Snapshot) const
{
	Super::GrabDebugSnapshot(Snapshot);
	const AEvacCharacter* Own = Cast<AEvacCharacter>(GetPawn());
	if (Snapshot == nullptr || !IsValid(Own))
	{
		return;
	}
	FVisualLogStatusCategory Category(TEXT("Evac"));
	Category.Add(TEXT("Role"), Own->IsA<AEvacSurvivorCharacter>() ? TEXT("bot") : TEXT("enemy"));
	Category.Add(TEXT("Behavior"), GetActiveBehavior());
	Category.Add(TEXT("State tree"),
		FString::Printf(TEXT("%s, running %d, ticking %d"), *UEnum::GetValueAsString(StateTree->GetStateTreeRunStatus()),
			StateTree->IsRunning() ? 1 : 0, StateTree->IsComponentTickEnabled() ? 1 : 0));
	Category.Add(TEXT("Target"), FString::Printf(TEXT("%s, visible %d"), *GetNameSafe(Target), bTargetVisible ? 1 : 0));

	FGameplayTagContainer OwnedTags;
	if (const UAbilitySystemComponent* ASC = Own->GetAbilitySystemComponent())
	{
		ASC->GetOwnedGameplayTags(OwnedTags);
	}
	Category.Add(TEXT("Tags"), OwnedTags.ToStringSimple());
	const UAnimInstance* Anim = Own->GetMesh()->GetAnimInstance();
	Category.Add(TEXT("Montage"), GetNameSafe(IsValid(Anim) ? Anim->GetCurrentActiveMontage() : nullptr));
	Category.Add(TEXT("Inputs"), FString::Printf(TEXT("0x%x"), HeldInputs));
	Category.Add(TEXT("Dead"), Own->IsDead() ? TEXT("1") : TEXT("0"));
	Category.Add(TEXT("In vehicle"), Own->IsInVehicle() ? TEXT("1") : TEXT("0"));

	float EnemyDistance = -1.f;
	const AEvacCharacter* NearestEnemy = FindNearestEnemy(Own, EnemyDistance);
	Category.Add(TEXT("Nearest enemy"), FString::Printf(TEXT("%s %.0f cm"), *GetNameSafe(NearestEnemy), EnemyDistance));
	Snapshot->Status.Add(Category);
}

#endif

void AEvacAIController::BeginPlay()
{
	Super::BeginPlay();
	if (AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>())
	{
		GameState->OnMatchPhaseChanged.AddUObject(this, &AEvacAIController::OnMatchPhaseChanged);
	}
	// Not checked in StartBrain: the engine possesses the pawns placed on a map before it creates the navigation.
	const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!IsValid(Navigation) || !IsValid(Navigation->GetDefaultNavDataInstance()))
	{
		UE_LOG(LogEvac, Warning, TEXT("AI: the map has no navigation, %s cannot walk"), *GetNameSafe(GetPawn()));
	}
}

void AEvacAIController::OnMatchPhaseChanged(const EEvacMatchPhase NewPhase)
{
	if (NewPhase == EEvacMatchPhase::Over)
	{
		StopThinking();
	}
}

void AEvacAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// Perception keeps the team the listener had when it was registered, so it has to be updated for this pawn.
	GetPerceptionComponent()->RequestStimuliListenerUpdate();
	HomeLocation = IsValid(InPawn) ? InPawn->GetActorLocation() : FVector::ZeroVector;
	Target = nullptr;
	bAlerted = false;
	bTargetVisible = false;
	HeldInputs = 0;
	bPawnDead = false;
	bSentTarget = false;
	bSentAlarm = false;
	NextLookTime = -1.0;

	const UEvacAIDefinition* Definition = GetAIDefinition();
	ApplySenses(Definition);
	// The senses may still be off after a previous pawn died, see UpdateLife.
	GetPerceptionComponent()->SetSenseEnabled(UAISense_Sight::StaticClass(), true);
	GetPerceptionComponent()->SetSenseEnabled(UAISense_Hearing::StaticClass(), true);
	GetPerceptionComponent()->OnTargetPerceptionUpdated.AddUniqueDynamic(this, &AEvacAIController::OnTargetPerceptionUpdated);

	// AI follows paths with movement input, like a player with a stick. Every machine picks the walk or run animation from the
	// replicated input, and the engine's velocity-driven path following produces input only while accelerating.
	const ACharacter* Possessed = Cast<ACharacter>(InPawn);
	UCharacterMovementComponent* PossessedMovement = IsValid(Possessed) ? Possessed->GetCharacterMovement() : nullptr;
	if (UEvacMovementComponent* Movement = Cast<UEvacMovementComponent>(PossessedMovement))
	{
		Movement->SetPathPace(1.f);
	}

	StartBrain();
	ListenTo(Cast<AEvacCharacter>(InPawn));
}

void AEvacAIController::OnUnPossess()
{
	StopListening();
	StopBrain(TEXT("Unpossessed"));
	ReleaseAbilityInputs();
	const ACharacter* Possessed = Cast<ACharacter>(GetPawn());
	UCharacterMovementComponent* PossessedMovement = IsValid(Possessed) ? Possessed->GetCharacterMovement() : nullptr;
	if (UEvacMovementComponent* Movement = Cast<UEvacMovementComponent>(PossessedMovement))
	{
		Movement->SetPathPace(0.f);
		Movement->SetTurnsWithMovement(false);
	}
	Super::OnUnPossess();
}

void AEvacAIController::ListenTo(AEvacCharacter* Own)
{
	if (!IsValid(Own))
	{
		return;
	}
	Own->OnDownChanged.AddUObject(this, &AEvacAIController::OnPawnDownChanged);
	Own->GetHealthSet()->OnDamaged.AddUObject(this, &AEvacAIController::OnPawnDamaged);
	// The bot may take over a survivor whose player left while it was down.
	UpdateLife();
}

void AEvacAIController::StopListening()
{
	if (AEvacCharacter* Own = Cast<AEvacCharacter>(GetPawn()))
	{
		Own->OnDownChanged.RemoveAll(this);
		Own->GetHealthSet()->OnDamaged.RemoveAll(this);
	}
}

void AEvacAIController::OnPawnDownChanged()
{
	const AEvacCharacter* Own = Cast<AEvacCharacter>(GetPawn());
	if (IsValid(Own) && Own->IsDead())
	{
		UpdateLife();
	}
	else
	{
		// A return into the vehicle seats the survivor right after this event, and the tree chooses by the seat as it starts.
		GetWorldTimerManager().SetTimerForNextTick(this, &AEvacAIController::UpdateLife);
	}
}

void AEvacAIController::OnPawnDamaged(const FGameplayEffectSpec& Spec, const float Damage)
{
	NoticeAttacker(Spec.GetContext().GetInstigator());
}

void AEvacAIController::ApplySenses(const UEvacAIDefinition* Definition)
{
	if (!IsValid(Definition))
	{
		return;
	}
	SightConfig->SightRadius = Definition->SightRadius;
	SightConfig->LoseSightRadius = FMath::Max(Definition->LoseSightRadius, Definition->SightRadius);
	SightConfig->PeripheralVisionAngleDegrees = Definition->VisionHalfAngle;
	GetPerceptionComponent()->ConfigureSense(*SightConfig);
	HearingConfig->HearingRange = Definition->HearingRange;
	GetPerceptionComponent()->ConfigureSense(*HearingConfig);
}

void AEvacAIController::OnTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus)
{
	AEvacCharacter* Other = Cast<AEvacCharacter>(Actor);
	if (IsValid(Other) && (Other->IsDead() || !IsCombatant(Other)))
	{
		return;
	}
	const FAISenseID SightId = UAISense::GetSenseID<UAISense_Sight>();
	if (Stimulus.Type == SightId)
	{
		if (Stimulus.WasSuccessfullySensed())
		{
			if (!IsValid(Target))
			{
				// Others may have come into sight in the same frame, and they are not known yet. ActorsPerceptionUpdated chooses.
				return;
			}
			// bTargetVisible is set after BecomeAlerted, which takes a new target only while the old one counts as unseen.
			// Someone else in view does not make the old target visible.
			BecomeAlerted(Other, Stimulus.StimulusLocation, /*bTellOthers=*/true);
			if (IsValid(Other) && Other == Target)
			{
				SetTargetVisible(true);
				LastSeenTime = GetWorld()->GetTimeSeconds();
			}
		}
		else if (IsValid(Other) && Other == Target)
		{
			LastKnownTargetLocation = Stimulus.StimulusLocation;
			SetTargetVisible(false);
		}
		return;
	}
	// The other sense is hearing, and the actor is whoever made the noise. A barrel is not a target, but the spot is worth a look.
	if (Stimulus.WasSuccessfullySensed())
	{
		BecomeAlerted(Other, Stimulus.StimulusLocation, /*bTellOthers=*/true);
	}
}

void AEvacAIController::ActorsPerceptionUpdated(const TArray<AActor*>& UpdatedActors)
{
	Super::ActorsPerceptionUpdated(UpdatedActors);

	if (!IsValid(Target))
	{
		LookForTarget();
	}
}

void AEvacAIController::BecomeAlerted(AEvacCharacter* InTarget, const FVector& Location, const bool bTellOthers)
{
	// The dead and the fallen notice nobody: perception, an alarm or a hit may still reach them before UpdateLife does.
	const AEvacCharacter* Own = Cast<AEvacCharacter>(GetPawn());
	if (IsValid(Own) && Own->IsDead())
	{
		return;
	}
	const bool bWasAlerted = bAlerted;
	bAlerted = true;
	if (IsValid(InTarget) && (!IsValid(Target) || InTarget == Target || !bTargetVisible))
	{
		Target = InTarget;
		// However the target was noticed, the time to forget it counts from now.
		LastSeenTime = GetWorld()->GetTimeSeconds();
	}
	LastKnownTargetLocation = Location;
	FaceTarget();
	if (!bWasAlerted && bTellOthers)
	{
		// Logged only by the character that noticed first, or everyone the alarm reaches would add a line.
		UE_LOG(LogEvac, Log, TEXT("%s is alerted: target %s, at %s"), *GetNameSafe(GetPawn()), *GetNameSafe(Target),
			*Location.ToCompactString());
	}
}

void AEvacAIController::ReplaceTarget(AEvacCharacter* NewTarget, const FVector& Location, const bool bVisible)
{
	Target = nullptr;
	BecomeAlerted(NewTarget, Location, /*bTellOthers=*/false);
	SetTargetVisible(bVisible);
}

void AEvacAIController::SetTargetVisible(const bool bVisible)
{
	bTargetVisible = bVisible;
	// When the target is lost, a focus that a task has set on something else, such as a fallen teammate, stays.
	if (bVisible || GetFocusActor() == Target)
	{
		FaceTarget();
	}
}

void AEvacAIController::FaceTarget()
{
	// Closer than this to the place there is nothing left to face, cm: the direction would flip as the character walks over it.
	constexpr double PlaceReached = 150.0;
	if (!IsValid(Target) || !IsValid(GetPawn()))
	{
		return;
	}
	if (bTargetVisible || IsKeptInMind(Target))
	{
		SetFocus(Target);
	}
	else if (FVector::Dist2D(LastKnownTargetLocation, GetPawn()->GetActorLocation()) > PlaceReached)
	{
		SetFocalPoint(LastKnownTargetLocation);
	}
	else
	{
		ClearFocus(EAIFocusPriority::Gameplay);
	}
}

double AEvacAIController::GetUnseenTime() const
{
	return GetWorld()->GetTimeSeconds() - LastSeenTime;
}

void AEvacAIController::RestartUnseenTime()
{
	LastSeenTime = GetWorld()->GetTimeSeconds();
}

void AEvacAIController::HearAlarm(AEvacCharacter* InTarget, const FVector& Location)
{
	// Not passed on: the alarm spreads only one radius from whoever noticed first.
	BecomeAlerted(InTarget, Location, /*bTellOthers=*/false);
}

void AEvacAIController::NoticeAttacker(AActor* Attacker)
{
	// A teammate's blast hurts too, but nobody turns on their own team for it.
	EEvacTeam Own = EEvacTeam::Survivors;
	EEvacTeam Theirs = EEvacTeam::Survivors;
	const bool bOwnSide = UEvacDamageLibrary::TryGetTeam(GetPawn(), Own)
		&& UEvacDamageLibrary::TryGetTeam(Attacker, Theirs)
		&& Own == Theirs;
	if (IsValid(Attacker) && Attacker != GetPawn() && !bOwnSide)
	{
		BecomeAlerted(Cast<AEvacCharacter>(Attacker), Attacker->GetActorLocation(), /*bTellOthers=*/true);
	}
}

void AEvacAIController::StandDown()
{
	UE_LOG(LogEvac, Log, TEXT("%s found nobody and stands down"), *GetNameSafe(GetPawn()));
	bAlerted = false;
	bTargetVisible = false;
	Target = nullptr;
	ClearFocus(EAIFocusPriority::Gameplay);
	UpdateBlackboard();
}

void AEvacAIController::SetAbilityInput(const EEvacAbilityInputID Input, const bool bDown)
{
	const AEvacCharacter* Own = Cast<AEvacCharacter>(GetPawn());
	UAbilitySystemComponent* ASC = IsValid(Own) ? Own->GetAbilitySystemComponent() : nullptr;
	const uint32 Bit = 1u << static_cast<uint32>(Input);
	if (!IsValid(ASC) || bDown == ((HeldInputs & Bit) != 0))
	{
		return;
	}
	// The same calls a player's keys make: a press starts the ability or reaches the running one, a release ends a burst.
	if (bDown)
	{
		HeldInputs |= Bit;
		ASC->AbilityLocalInputPressed(static_cast<int32>(Input));
	}
	else
	{
		HeldInputs &= ~Bit;
		ASC->AbilityLocalInputReleased(static_cast<int32>(Input));
	}
}

void AEvacAIController::StopThinking()
{
	// Otherwise the tree of a revived bot would start again.
	StopListening();
	StopBrain(TEXT("Match over"));
	ReleaseAbilityInputs();
	StopMovement();
	ClearFocus(EAIFocusPriority::Gameplay);
	SetActorTickEnabled(false);
}

bool AEvacAIController::IsAbilityInputDown(const EEvacAbilityInputID Input) const
{
	return (HeldInputs & (1u << static_cast<uint32>(Input))) != 0;
}

void AEvacAIController::ReleaseAbilityInputs()
{
	// Number of bits in HeldInputs.
	constexpr uint32 InputCount = 32;
	for (uint32 Index = 0; Index < InputCount; ++Index)
	{
		if ((HeldInputs & (1u << Index)) != 0)
		{
			SetAbilityInput(static_cast<EEvacAbilityInputID>(Index), /*bDown=*/false);
		}
	}
	HeldInputs = 0;
}

void AEvacAIController::Tick(const float DeltaSeconds)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AEvacAIController::Tick);
	Super::Tick(DeltaSeconds);

	const AEvacCharacter* Own = Cast<AEvacCharacter>(GetPawn());
	if (!IsValid(Own) || bPawnDead)
	{
		return;
	}
	UpdateFacing(Own);

	// Keep the last known location fresh while the target is in sight.
	if (IsValid(Target) && bTargetVisible)
	{
		LastKnownTargetLocation = Target->GetActorLocation();
		LastSeenTime = GetWorld()->GetTimeSeconds();
	}
	UpdateTarget();
	UpdateBlackboard();
	SendKnowledgeEvents();
}

void AEvacAIController::UpdateLife()
{
	const AEvacCharacter* Own = Cast<AEvacCharacter>(GetPawn());
	if (!IsValid(Own) || Own->IsDead() == bPawnDead)
	{
		return;
	}
	const bool bDead = Own->IsDead();
	bPawnDead = bDead;
	// The senses are off while the body is down: they cost traces and would only report to a controller that ignores them.
	GetPerceptionComponent()->SetSenseEnabled(UAISense_Sight::StaticClass(), !bDead);
	GetPerceptionComponent()->SetSenseEnabled(UAISense_Hearing::StaticClass(), !bDead);
	if (bDead)
	{
		StopBrain(TEXT("Dead"));
		ReleaseAbilityInputs();
		StopMovement();
		ClearFocus(EAIFocusPriority::Gameplay);
	}
	else
	{
		// A fallen bot was revived or is back at a checkpoint: its tree starts over from the top.
		Target = nullptr;
		bTargetVisible = false;
		// With the senses off, nobody reported who went out of sight.
		GetPerceptionComponent()->ForgetAll();
		// The new tree starts without a target, so it has to be told about the first one even if the old tree had one.
		bSentTarget = false;
		NextLookTime = -1.0;
		StartBrain();
	}
}

void AEvacAIController::UpdateFacing(const AEvacCharacter* Own) const
{
	// A player's character always turns with the camera, but AI has none.
	if (UEvacMovementComponent* Movement = IsValid(Own) ? Own->GetEvacMovement() : nullptr)
	{
		Movement->SetTurnsWithMovement(GetFocalPoint() == FAISystem::InvalidLocation);
	}
}

void AEvacAIController::UpdateTarget()
{
	// Perception reports everyone who comes into sight at once. This check is for those reported before they counted as targets,
	// such as a player who has just gotten out of the helicopter.
	constexpr double LookInterval = 0.25;
	const double Now = GetWorld()->GetTimeSeconds();
	if (!IsValid(Target))
	{
		if (Now < NextLookTime)
		{
			return;
		}
		NextLookTime = Now + LookInterval;
		LookForTarget();
		return;
	}

	const UEvacAIDefinition* Definition = GetAIDefinition();
	const bool bTargetGone = Target->IsDead() || !IsCombatant(Target);
	const double UnseenTime = GetUnseenTime();
	const bool bUnseen = !bTargetVisible && IsValid(Definition);
	const bool bForgotten = bUnseen && !IsKeptInMind(Target) && UnseenTime > Definition->ForgetTargetTime;
	const bool bTargetHidden = bUnseen && UnseenTime > Definition->SwitchTargetTime;
	if (bTargetGone || bForgotten)
	{
		Target = nullptr;
		bTargetVisible = false;
		ClearFocus(EAIFocusPriority::Gameplay);
		if (AEvacCharacter* Next = FindVisibleTarget())
		{
			bTargetVisible = true;
			BecomeAlerted(Next, Next->GetActorLocation(), /*bTellOthers=*/false);
		}
	}
	else if (bTargetHidden)
	{
		// Someone else may be in plain view. They were reported earlier, so perception does not report them again.
		AEvacCharacter* Next = FindVisibleTarget();
		if (IsValid(Next) && Next != Target)
		{
			// Must come before bTargetVisible is set: BecomeAlerted takes a new target only while the old one counts as unseen.
			BecomeAlerted(Next, Next->GetActorLocation(), /*bTellOthers=*/false);
			SetTargetVisible(true);
		}
		else if (IsValid(Next))
		{
			// The target itself is in view. It was already in sight when it became the target, so there was no report.
			SetTargetVisible(true);
		}
	}
}

bool AEvacAIController::CanSeeNow(const AActor* Actor) const
{
	TArray<AActor*> Seen;
	GetAIPerceptionComponent()->GetCurrentlyPerceivedActors(UAISense_Sight::StaticClass(), Seen);
	return Seen.Contains(Actor);
}

void AEvacAIController::LookForTarget()
{
	AEvacCharacter* Seen = FindVisibleTarget();
	if (IsValid(Seen))
	{
		BecomeAlerted(Seen, Seen->GetActorLocation(), /*bTellOthers=*/true);
		// The dead and the fallen take nobody.
		SetTargetVisible(Target == Seen);
	}
}

AEvacCharacter* AEvacAIController::FindVisibleTarget() const
{
	const APawn* Self = GetPawn();
	if (!IsValid(Self))
	{
		return nullptr;
	}
	TArray<AActor*> Seen;
	GetAIPerceptionComponent()->GetCurrentlyPerceivedActors(UAISense_Sight::StaticClass(), Seen);
	AEvacCharacter* Nearest = nullptr;
	float NearestDistance = TNumericLimits<float>::Max();
	for (AActor* Actor : Seen)
	{
		AEvacCharacter* Other = Cast<AEvacCharacter>(Actor);
		if (!IsValid(Other)
			|| Other->IsDead()
			|| !IsCombatant(Other)
			|| GetTeamAttitudeTowards(*Other) != ETeamAttitude::Hostile)
		{
			continue;
		}
		const float Distance = FVector::DistSquared(Self->GetActorLocation(), Other->GetActorLocation());
		if (Distance < NearestDistance)
		{
			NearestDistance = Distance;
			Nearest = Other;
		}
	}
	return Nearest;
}
