#include "Interaction/EvacAbilityTask_WalkTo.h"

#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorCharacter.h"

namespace EvacWalkTo
{
	constexpr float StandingSpeed = 20.f;

	/** The stick input that gives WalkSpeed even when the character could run faster. Never too weak to start moving. */
	float GetPace(const UEvacMovementComponent* Movement)
	{
		constexpr float WeakestPush = 0.1f;
		const float MaxSpeed = IsValid(Movement) ? Movement->GetMaxSpeed() : 0.f;
		return FMath::Clamp(UEvacAbilityTask_WalkTo::WalkSpeed / FMath::Max(1.f, MaxSpeed), WeakestPush, 1.f);
	}
}

UEvacAbilityTask_WalkTo::UEvacAbilityTask_WalkTo()
{
	bTickingTask = true;
}

UEvacAbilityTask_WalkTo* UEvacAbilityTask_WalkTo::WalkTo(UGameplayAbility* OwningAbility, const FVector& Location, const float Yaw,
	const float MaxTime)
{
	UEvacAbilityTask_WalkTo* Task = NewAbilityTask<UEvacAbilityTask_WalkTo>(OwningAbility);
	Task->Character = Cast<AEvacSurvivorCharacter>(Task->GetAvatarActor());
	Task->Spot = Location;
	Task->SpotYaw = Yaw;
	Task->TimeLeft = MaxTime;
	return Task;
}

void UEvacAbilityTask_WalkTo::GoRound(const TArray<FVector>& InCorners)
{
	Corners = InCorners;
	if (!IsValid(Character) || Corners.IsEmpty())
	{
		return;
	}
	double Way = FVector::Dist2D(Corners.Last(), Spot);
	FVector From = Character->GetActorLocation();
	for (const FVector& Corner : Corners)
	{
		Way += FVector::Dist2D(From, Corner);
		From = Corner;
	}
	TimeLeft += static_cast<float>(Way) / WalkSpeed;
}

void UEvacAbilityTask_WalkTo::Activate()
{
	Super::Activate();
	if (!IsValid(Character))
	{
		Finish(/*bArrived=*/false);
		return;
	}
	Character->GetEvacMovement()->SetFacingOverride(this, SpotYaw);
}

float UEvacAbilityTask_WalkTo::GetPush(const float Distance, const float Speed, const float Braking, const float Pace)
{
	// Closer than this no input is needed, cm.
	constexpr float LastStep = 3.f;
	const float StopsIn = Braking > 0.f ? Speed * Speed / (2.f * Braking) : 0.f;
	return Distance > FMath::Max(StopsIn, LastStep) ? Pace : 0.f;
}

void UEvacAbilityTask_WalkTo::TickTask(const float DeltaTime)
{
	Super::TickTask(DeltaTime);
	if (bDone)
	{
		return;
	}
	if (!IsValid(Character) || Character->IsDead())
	{
		Finish(/*bArrived=*/false);
		return;
	}
	TimeLeft -= DeltaTime;
	PassCorners();
	if (Corners.Num() > 0)
	{
		WalkToCorner(DeltaTime);
		return;
	}

	// Above this speed the character has not stopped yet, cm/s.
	constexpr float StoppedSpeed = 40.f;
	const FVector ToSpot = (Spot - Character->GetActorLocation()) * FVector(1.f, 1.f, 0.f);
	const float Distance = ToSpot.Size();
	const float Speed = Character->GetVelocity().Size2D();
	const float Turn = FMath::Abs(FRotator::NormalizeAxis(SpotYaw - Character->GetActorRotation().Yaw));
	if (Distance <= ArriveDistance && Speed < StoppedSpeed && Turn <= ArriveAngle)
	{
		Finish(/*bArrived=*/true);
		return;
	}
	const bool bStands = Distance > ArriveDistance && Speed < EvacWalkTo::StandingSpeed;
	StandingTime = bStands ? StandingTime + DeltaTime : 0.f;
	if (TimeLeft <= 0.f || StandingTime >= HeldTime)
	{
		Finish(/*bArrived=*/Distance <= NearEnough);
		return;
	}
	if (Character->IsLocallyControlled())
	{
		// What slows the character without input, see UEvacMovementComponent: braking plus a share of the speed.
		const UEvacMovementComponent* Movement = Character->GetEvacMovement();
		const float Braking = Movement->BrakingDecelerationWalking + Movement->BrakingFriction * Movement->BrakingFrictionFactor * Speed;
		const float Push = GetPush(Distance, Speed, Braking, EvacWalkTo::GetPace(Movement));
		if (Push > 0.f)
		{
			Character->AddMovementInput(ToSpot.GetSafeNormal(), Push);
		}
	}
}

void UEvacAbilityTask_WalkTo::PassCorners()
{
	// A corner within this distance is passed without stopping, cm.
	constexpr float CornerCut = 22.f;
	while (Corners.Num() > 0)
	{
		const FVector Place = Character->GetActorLocation();
		const bool bReached = FVector::Dist2D(Corners[0], Place) < CornerCut;
		// The server sees a remote player walk and passes the corners after them.
		const bool bLeftBehind = !Character->IsLocallyControlled() && FVector::Dist2D(Spot, Place) < FVector::Dist2D(Spot, Corners[0]);
		if (!bReached && !bLeftBehind)
		{
			return;
		}
		Corners.RemoveAt(0);
	}
}

void UEvacAbilityTask_WalkTo::WalkToCorner(const float DeltaTime)
{
	StandingTime = Character->GetVelocity().Size2D() < EvacWalkTo::StandingSpeed ? StandingTime + DeltaTime : 0.f;
	if (TimeLeft <= 0.f || StandingTime >= HeldTime)
	{
		Finish(/*bArrived=*/false);
	}
	else if (Character->IsLocallyControlled())
	{
		const FVector ToCorner = (Corners[0] - Character->GetActorLocation()).GetSafeNormal2D();
		Character->AddMovementInput(ToCorner, EvacWalkTo::GetPace(Character->GetEvacMovement()));
	}
}

void UEvacAbilityTask_WalkTo::Finish(const bool bArrived)
{
	if (bDone)
	{
		return;
	}
	bDone = true;
	if (ShouldBroadcastAbilityTaskDelegates())
	{
		OnDone.Broadcast(bArrived);
	}
	EndTask();
}

void UEvacAbilityTask_WalkTo::OnDestroy(const bool bInOwnerFinished)
{
	if (IsValid(Character))
	{
		Character->GetEvacMovement()->ClearFacingOverride(this);
	}
	Super::OnDestroy(bInOwnerFinished);
}
