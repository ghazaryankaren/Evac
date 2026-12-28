#include "AI/EvacBotPathFollowingComponent.h"

#include "AI/EvacBotDefinition.h"
#include "AIController.h"
#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Evac.h"
#include "NavigationData.h"
#include "NavigationSystem.h"

namespace EvacSidestep
{
	/** Path following gives input every frame. After a longer gap than this, s, it has stopped, or a new match has begun. */
	constexpr double LongestPushGap = 0.25;

	/** Weaker input than this is not trying to get anywhere, and a sidestep is never weaker. A share of full input. */
	constexpr double LeastPush = 0.5;

	/** Beyond this distance from where the count started the bot has moved, cm. */
	constexpr double MovedDistance = 10.0;

	/** How far ahead the bot checks for what blocks it, cm. */
	constexpr double ProbeDistance = 10.0;

	/** The room a sidestep needs, and how far along it the navmesh is checked, cm. */
	constexpr double SidestepRoom = 100.0;
	constexpr double SidestepReach = 60.0;
	const FVector NavigationReach(30.f, 30.f, 100.f);

	/** A sidestep goes along the obstacle, and away from it by this share. */
	constexpr double AwayShare = 0.5;
}

void UEvacBotPathFollowingComponent::OnRegister()
{
	Super::OnRegister();
	PostProcessMove.BindUObject(this, &UEvacBotPathFollowingComponent::OnPostProcessMove);
}

void UEvacBotPathFollowingComponent::OnPostProcessMove(UPathFollowingComponent* Component, FVector& InOutMoveInput)
{
	// A copy: the reference is to the engine's own field, which is reset if a listener of OnWayBlocked stops the move.
	const FVector Push = InOutMoveInput;
	InOutMoveInput = StepAsideIfBlocked(Push);
}

FVector UEvacBotPathFollowingComponent::StepAsideIfBlocked(const FVector& Push)
{
	using namespace EvacSidestep;
	const AAIController* AI = Cast<AAIController>(GetOwner());
	const AEvacSurvivorCharacter* Bot = IsValid(AI) ? Cast<AEvacSurvivorCharacter>(AI->GetPawn()) : nullptr;
	const UEvacBotDefinition* Definition = IsValid(Bot) ? Bot->GetBotDefinition() : nullptr;
	const UWorld* World = GetWorld();
	if (!IsValid(Definition)
		|| Definition->BlockedSidestepDelay <= 0.f
		|| !IsValid(World)
		|| !Bot->GetEvacMovement()->IsMovingOnGround())
	{
		BlockedSince = -1.0;
		SidestepUntil = -1.0;
		bRepathAfterSidestep = false;
		return Push;
	}

	const double Now = World->GetTimeSeconds();
	const bool bContinued = LastPathPushTime >= 0.0 && Now >= LastPathPushTime && Now - LastPathPushTime < LongestPushGap;
	LastPathPushTime = Now;

	if (bContinued && Now < SidestepUntil)
	{
		return SidestepDirection * FMath::Max(Push.Size(), LeastPush);
	}
	if (bRepathAfterSidestep)
	{
		FinishSidestep();
	}
	const bool bMoved = FVector::DistSquared(Bot->GetActorLocation(), BlockedAnchor) > FMath::Square(MovedDistance);
	if (!bContinued || BlockedSince < 0.0 || bMoved || Push.Size() < LeastPush)
	{
		RestartBlockedCount(Bot->GetActorLocation(), Now);
		return Push;
	}
	if (Now - BlockedSince < Definition->BlockedSidestepDelay)
	{
		return Push;
	}

	// The bot has pushed for that long without moving. Check what a short step along the push runs into.
	const FVector Along = Push.GetSafeNormal2D();
	FHitResult Block;
	if (Along.IsNearlyZero() || !IsStepBlocked(Bot, Along * ProbeDistance, Block))
	{
		// Nothing blocks the push, so something else holds the bot, and a sidestep would not free it.
		RestartBlockedCount(Bot->GetActorLocation(), Now);
		return Push;
	}
	return StartSidestep(Bot, Push, Along, Block, Definition->SidestepTime);
}

void UEvacBotPathFollowingComponent::RestartBlockedCount(const FVector& Location, const double Now)
{
	BlockedAnchor = Location;
	BlockedSince = Now;
}

FVector UEvacBotPathFollowingComponent::StartSidestep(const AEvacSurvivorCharacter* Bot, const FVector& Push, const FVector& Along,
	const FHitResult& Block, const float Duration)
{
	if (!IsValid(Bot))
	{
		return Push;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	AEvacCharacter* InTheWay = nullptr;
	SidestepDirection = ChooseSidestep(Bot, Along, Block, InTheWay);
	OnWayBlocked.Broadcast(InTheWay);
	SidestepUntil = Now + Duration;
	bRepathAfterSidestep = true;
	UE_LOG(LogEvac, Display, TEXT("EVAC_SIDESTEP %s pressed %.1f s into %s.%s at %s: steps toward %s for %.1f s, then a new path"),
		*Bot->GetName(), Now - BlockedSince, *GetNameSafe(Block.GetActor()), *GetNameSafe(Block.GetComponent()),
		*Bot->GetActorLocation().ToCompactString(), *SidestepDirection.ToCompactString(), Duration);
	BlockedSince = -1.0;
	return SidestepDirection * FMath::Max(Push.Size(), EvacSidestep::LeastPush);
}

void UEvacBotPathFollowingComponent::FinishSidestep()
{
	bRepathAfterSidestep = false;
	SidestepUntil = -1.0;
	BlockedSince = -1.0;
	// The old path still runs past the corner that the bot got caught on. Invalidating it has it recalculated from where the bot
	// stands, and the move keeps its goal.
	if (const FNavPathSharedPtr CurrentPath = GetPath(); CurrentPath.IsValid())
	{
		CurrentPath->Invalidate();
	}
}

FVector UEvacBotPathFollowingComponent::ChooseSidestep(const AEvacSurvivorCharacter* InBot, const FVector& InAlong,
	const FHitResult& InBlock, AEvacCharacter*& OutInTheWay)
{
	using namespace EvacSidestep;
	// The bot is blocked by the character it pushes into or, at a corner, by the one standing where it would sidestep.
	OutInTheWay = Cast<AEvacCharacter>(InBlock.GetActor());
	if (!IsValid(InBot))
	{
		return FVector::ZeroVector;
	}
	// Along the obstacle and slightly away from it: first to the side the push leans toward, then to the other, then straight back. Takes
	// the first one that has room and ends on the navmesh, because no path starts off it. If there is none, takes the first one with room.
	FVector Away = InBlock.ImpactNormal.GetSafeNormal2D();
	if (Away.IsNearlyZero())
	{
		Away = -InAlong;
	}
	const FVector Side(-Away.Y, Away.X, 0.f);
	const FVector Lean = FVector::DotProduct(Side, InAlong) >= 0.f ? Side : -Side;
	const FVector Choices[] = { (Lean + Away * AwayShare).GetSafeNormal(), (-Lean + Away * AwayShare).GetSafeNormal(), Away };
	const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(InBot->GetWorld());
	const FVector Location = InBot->GetActorLocation();
	const float HalfHeight = InBot->GetCapsuleComponent()->GetCollisionShape().GetCapsuleHalfHeight();
	FVector Chosen = Away;
	bool bFreeFound = false;
	for (const FVector& Choice : Choices)
	{
		FHitResult Probe;
		if (IsStepBlocked(InBot, Choice * SidestepRoom, Probe))
		{
			OutInTheWay = IsValid(OutInTheWay) ? OutInTheWay : Cast<AEvacCharacter>(Probe.GetActor());
			continue;
		}
		FNavLocation OnNavigation;
		const FVector Feet = Location + Choice * SidestepReach - FVector(0.f, 0.f, HalfHeight);
		if (IsValid(Navigation) && Navigation->ProjectPointToNavigation(Feet, OnNavigation, NavigationReach))
		{
			return Choice;
		}
		if (!bFreeFound)
		{
			Chosen = Choice;
			bFreeFound = true;
		}
	}
	return Chosen;
}

bool UEvacBotPathFollowingComponent::IsStepBlocked(const AEvacSurvivorCharacter* InBot, const FVector& InStep, FHitResult& OutBlock)
{
	if (!IsValid(InBot))
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacSidestep), /*bInTraceComplex=*/false, InBot);
	FCollisionResponseParams Responses;
	InBot->GetEvacMovement()->InitCollisionParams(Params, Responses);
	const UCapsuleComponent* Capsule = InBot->GetCapsuleComponent();
	const FVector Start = Capsule->GetComponentLocation();
	return InBot->GetWorld()->SweepSingleByChannel(OutBlock, Start, Start + InStep, Capsule->GetComponentQuat(),
		Capsule->GetCollisionObjectType(), Capsule->GetCollisionShape(), Params, Responses);
}
