#include "AI/EvacBotController.h"

#include "AI/EvacBotDefinition.h"
#include "AI/EvacBotPathFollowingComponent.h"
#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/World.h"
#include "Evac.h"
#include "EvacGameplayTags.h"
#include "Interaction/EvacInteractableComponent.h"
#include "TimerManager.h"
#include "Vehicle/EvacRideable.h"
#include "Vehicle/EvacRiderComponent.h"
#include "VisualLogger/VisualLoggerTypes.h"

namespace
{
#if ENABLE_VISUAL_LOG
	const TCHAR* DescribeDoor(const UEvacInteractableComponent* Door)
	{
		if (!IsValid(Door))
		{
			return TEXT("none");
		}
		return Door->IsInteractionEnabled() ? TEXT("open") : TEXT("closed");
	}
#endif
}

AEvacBotController::AEvacBotController(const FObjectInitializer& ObjectInitializer /*= FObjectInitializer::Get()*/)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UEvacBotPathFollowingComponent>(TEXT("PathFollowingComponent")))
{
}

AEvacSurvivorCharacter* AEvacBotController::GetLeader() const
{
	const AEvacSurvivorCharacter* Self = Cast<AEvacSurvivorCharacter>(GetPawn());
	if (!IsValid(Self) || !IsValid(Self->GetBotDefinition()))
	{
		return nullptr;
	}
	AEvacSurvivorCharacter* Nearest = nullptr;
	float NearestDistance = TNumericLimits<float>::Max();
	for (AEvacSurvivorCharacter* Other : AEvacSurvivorCharacter::FindAll(GetWorld()))
	{
		if (Other != Self && Other->HasPlayer())
		{
			const float Distance = FVector::DistSquared(Other->GetActorLocation(), Self->GetActorLocation());
			if (Distance < NearestDistance)
			{
				NearestDistance = Distance;
				Nearest = Other;
			}
		}
	}
	return Nearest;
}

void AEvacBotController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(LetThroughTimerHandle);
	GetWorldTimerManager().ClearTimer(WatchTimerHandle);
	Super::EndPlay(EndPlayReason);
}

void AEvacBotController::ListenTo(AEvacCharacter* Own)
{
	Super::ListenTo(Own);
	if (UEvacBotPathFollowingComponent* Following = Cast<UEvacBotPathFollowingComponent>(GetPathFollowingComponent()))
	{
		Following->OnWayBlocked.AddUObject(this, &AEvacBotController::OnWayBlocked);
	}
	// Nothing reports that another player has become the nearest one or that an enemy in the way is dealt with, so both are
	// polled.
	constexpr float WatchInterval = 0.1f;
	GetWorldTimerManager().SetTimer(WatchTimerHandle, this, &AEvacBotController::WatchLeader, WatchInterval, /*InbLoop=*/true);
	WatchLeader();
}

void AEvacBotController::StopListening()
{
	GetWorldTimerManager().ClearTimer(WatchTimerHandle);
	if (AEvacSurvivorCharacter* Leader = WatchedLeader.Get())
	{
		Leader->OnDownChanged.RemoveAll(this);
		Leader->GetRider()->OnVehicleChanged.RemoveAll(this);
	}
	WatchedLeader = nullptr;
	StopLettingThrough();
	if (UEvacBotPathFollowingComponent* Following = Cast<UEvacBotPathFollowingComponent>(GetPathFollowingComponent()))
	{
		Following->OnWayBlocked.RemoveAll(this);
	}
	Super::StopListening();
}

void AEvacBotController::WatchLeader()
{
	AEvacSurvivorCharacter* Leader = GetLeader();
	if (Leader != WatchedLeader.Get())
	{
		if (AEvacSurvivorCharacter* Before = WatchedLeader.Get())
		{
			Before->OnDownChanged.RemoveAll(this);
			Before->GetRider()->OnVehicleChanged.RemoveAll(this);
		}
		WatchedLeader = Leader;
		if (IsValid(Leader))
		{
			Leader->OnDownChanged.AddUObject(this, &AEvacBotController::OnLeaderChanged);
			Leader->GetRider()->OnVehicleChanged.AddUObject(this, &AEvacBotController::OnLeaderChanged);
		}
	}
	SendLeaderEvents();
}

void AEvacBotController::OnLeaderChanged()
{
	SendLeaderEvents();
}

void AEvacBotController::SendLeaderEvents()
{
	const bool bLift = IsValid(FindFallenTeammate());
	const bool bRide = ShouldRideWithLeader();
	const bool bLiftChanged = bLift != bSentLift;
	const bool bRideChanged = bRide != bSentRide;
	bSentLift = bLift;
	bSentRide = bRide;
	if (bLiftChanged)
	{
		SendTreeEvent(UE::Evac::GameplayTags::Event_AI_LiftChanged);
	}
	if (bRideChanged)
	{
		SendTreeEvent(UE::Evac::GameplayTags::Event_AI_RideChanged);
	}
}

bool AEvacBotController::ShouldRideWithLeader() const
{
	const AEvacCharacter* Own = Cast<AEvacCharacter>(GetPawn());
	if (IsValid(Own) && Own->IsInVehicle())
	{
		// The riding state is also the one that gets the bot out.
		return true;
	}
	const AEvacSurvivorCharacter* Leader = GetLeader();
	return IsValid(Leader) && Leader->IsInVehicle() && !IsClearingWay();
}

void AEvacBotController::NoticeAttacker(AActor* Attacker)
{
	LastHurtTime = GetWorld()->GetTimeSeconds();
	Super::NoticeAttacker(Attacker);
}

void AEvacBotController::OnWayBlocked(AEvacCharacter* InTheWay)
{
	FightOff(InTheWay);
}

void AEvacBotController::FightOff(AEvacCharacter* InTheWay)
{
	// How long the bot fights before it tries to get past again, s.
	constexpr double ClearWayTime = 4.0;
	const AEvacCharacter* Own = Cast<AEvacCharacter>(GetPawn());
	if (!IsValid(Own) || !IsValid(InTheWay) || InTheWay->IsDead() || InTheWay->GetTeam() == Own->GetTeam())
	{
		return;
	}
	UE_LOG(LogEvac, Verbose, TEXT("%s fights %s off its way"), *Own->GetName(), *InTheWay->GetName());
	ReplaceTarget(InTheWay, InTheWay->GetActorLocation(), /*bVisible=*/true);
	if (GetTarget() == InTheWay)
	{
		InWay = InTheWay;
		ClearWayUntil = GetWorld()->GetTimeSeconds() + ClearWayTime;
	}
}

bool AEvacBotController::IsClearingWay() const
{
	// The enemy counts as near within this distance, cm. Leaves room for backing off during the fight, or the bot would keep
	// changing its mind.
	constexpr float Near = 800.f;
	const AEvacCharacter* Enemy = InWay.Get();
	return IsValid(Enemy)
		&& !Enemy->IsDead()
		&& IsValid(GetPawn())
		&& GetWorld()->GetTimeSeconds() < ClearWayUntil
		&& FVector::DistSquared(Enemy->GetActorLocation(), GetPawn()->GetActorLocation()) < FMath::Square(Near);
}

AEvacSurvivorCharacter* AEvacBotController::FindFallenTeammate() const
{
	// The tree decides only several times a second, so the teammate may have been revived since the last choice.
	const AEvacSurvivorCharacter* Self = Cast<AEvacSurvivorCharacter>(GetPawn());
	const bool bCanLift = IsValid(Self) && IsValid(Self->GetBotDefinition()) && !Self->IsDead() && !Self->IsInVehicle();
	AEvacSurvivorCharacter* Fallen = LiftTarget.Get();
	const bool bHasFallen = bCanLift && IsValid(Fallen) && Fallen->IsDead();
	return bHasFallen ? Fallen : nullptr;
}

void AEvacBotController::TurnOn(AEvacCharacter* Enemy)
{
	if (IsValid(Enemy))
	{
		ReplaceTarget(Enemy, Enemy->GetActorLocation(), CanSeeNow(Enemy));
	}
}

void AEvacBotController::SetLiftTarget(AEvacSurvivorCharacter* Fallen)
{
	LiftTarget = Fallen;
	SendLeaderEvents();
}

const AEvacSurvivorCharacter* AEvacBotController::GetLiftTarget() const
{
	return LiftTarget.Get();
}

void AEvacBotController::LetLeaderThrough(const float Seconds)
{
	const AEvacSurvivorCharacter* Bot = Cast<AEvacSurvivorCharacter>(GetPawn());
	if (IsValid(Bot) && IsValid(Bot->GetBotDefinition()))
	{
		// Setting this on the server is enough: it moves the bot, and the bot's player is always the host.
		Bot->GetEvacMovement()->SetPassesTeammates(this, /*bPasses=*/true);
		if (GetWorldTimerManager().GetTimerRemaining(LetThroughTimerHandle) < Seconds)
		{
			GetWorldTimerManager().SetTimer(LetThroughTimerHandle, this, &AEvacBotController::StopLettingThrough, Seconds,
				/*InbLoop=*/false);
		}
	}
}

void AEvacBotController::StopLettingThrough()
{
	GetWorldTimerManager().ClearTimer(LetThroughTimerHandle);
	const AEvacCharacter* Bot = Cast<AEvacCharacter>(GetPawn());
	if (UEvacMovementComponent* Movement = IsValid(Bot) ? Bot->GetEvacMovement() : nullptr)
	{
		Movement->SetPassesTeammates(this, /*bPasses=*/false);
	}
}

#if ENABLE_VISUAL_LOG

void AEvacBotController::GrabDebugSnapshot(FVisualLogEntry* Snapshot) const
{
	Super::GrabDebugSnapshot(Snapshot);
	const AEvacCharacter* Own = Cast<AEvacCharacter>(GetPawn());
	if (Snapshot == nullptr || !IsValid(Own) || Snapshot->Status.IsEmpty())
	{
		return;
	}
	// The category that the base class has just added.
	FVisualLogStatusCategory& Category = Snapshot->Status.Last();
	const AEvacSurvivorCharacter* Leader = GetLeader();
	const AActor* LeaderVehicle = IsValid(Leader) ? Leader->GetCurrentVehicle() : nullptr;
	const IEvacRideable* Ride = Cast<IEvacRideable>(LeaderVehicle);
	const UEvacInteractableComponent* Door = Ride != nullptr ? Ride->GetPassengerDoor() : nullptr;
	const float DoorDistance = IsValid(Door) ? FVector::Dist2D(Door->GetComponentLocation(), Own->GetActorLocation()) : -1.f;
	Category.Add(TEXT("Leader in vehicle"), IsValid(LeaderVehicle) ? TEXT("1") : TEXT("0"));
	Category.Add(TEXT("Leader"),
		FString::Printf(TEXT("%s in %s (door %s, %.0f cm)"), *GetNameSafe(Leader), *GetNameSafe(LeaderVehicle), DescribeDoor(Door),
			DoorDistance));
}

#endif
