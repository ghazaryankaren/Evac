#include "AI/EvacEnemyController.h"

#include "AbilitySystemComponent.h"
#include "AI/EvacEnemyDefinition.h"
#include "AI/EvacVehicleAwarenessComponent.h"
#include "Characters/EvacEnemyCharacter.h"
#include "EvacGameplayTags.h"
#include "Vehicle/EvacVehicle.h"

AEvacEnemyController::AEvacEnemyController()
{
	VehicleAwareness = CreateDefaultSubobject<UEvacVehicleAwarenessComponent>(TEXT("VehicleAwareness"));
}

const UEvacEnemyDefinition* AEvacEnemyController::GetEnemyDefinition() const
{
	const AEvacEnemyCharacter* Enemy = Cast<AEvacEnemyCharacter>(GetPawn());
	return IsValid(Enemy) ? Enemy->GetEnemyDefinition() : nullptr;
}

void AEvacEnemyController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	SetUnawareTag(IsValid(GetEnemyDefinition()) && !IsAlerted());
}

void AEvacEnemyController::OnUnPossess()
{
	SetUnawareTag(false);
	Super::OnUnPossess();
}

void AEvacEnemyController::StartBrain()
{
	Super::StartBrain();
	VehicleAwareness->StartLooking();
}

void AEvacEnemyController::StopBrain(const FString& Reason)
{
	VehicleAwareness->StopLooking();
	Super::StopBrain(Reason);
}

void AEvacEnemyController::StandDown()
{
	VehicleAwareness->ForgetVehicle();
	Super::StandDown();
}

void AEvacEnemyController::SetUnawareTag(const bool bUnaware)
{
	const AEvacCharacter* Controlled = Cast<AEvacCharacter>(GetPawn());
	UAbilitySystemComponent* ASC = IsValid(Controlled) ? Controlled->GetAbilitySystemComponent() : nullptr;
	if (!IsValid(ASC))
	{
		return;
	}
	const bool bHas = ASC->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Unaware);
	if (bUnaware && !bHas)
	{
		ASC->AddLooseGameplayTag(UE::Evac::GameplayTags::State_Unaware);
	}
	else if (!bUnaware && bHas)
	{
		ASC->RemoveLooseGameplayTag(UE::Evac::GameplayTags::State_Unaware);
	}
}

void AEvacEnemyController::BecomeAlerted(AEvacCharacter* InTarget, const FVector& Location, const bool bTellOthers)
{
	const bool bWasAlerted = IsAlerted();
	Super::BecomeAlerted(InTarget, Location, bTellOthers);
	if (!IsAlerted())
	{
		// The dead notice nobody.
		return;
	}
	SetUnawareTag(false);
	if (bTellOthers && !bWasAlerted)
	{
		RaiseAlarm();
	}
}

void AEvacEnemyController::RaiseAlarm() const
{
	const UEvacEnemyDefinition* Definition = GetEnemyDefinition();
	if (!IsValid(Definition) || !IsValid(GetPawn()))
	{
		return;
	}
	const FVector Here = GetPawn()->GetActorLocation();
	for (const AEvacEnemyCharacter* Enemy : AEvacEnemyCharacter::FindAll(this))
	{
		AEvacAIController* Other = Cast<AEvacAIController>(Enemy->GetController());
		if (IsValid(Other) && Other != this && FVector::Dist(Enemy->GetActorLocation(), Here) <= Definition->AlarmRadius)
		{
			Other->HearAlarm(GetTarget(), GetLastKnownTargetLocation());
		}
	}
}

bool AEvacEnemyController::IsKeptInMind(const AEvacCharacter* Somebody) const
{
	return IsValid(Somebody) && VehicleAwareness->IsChasing(Somebody->GetCurrentVehicle());
}

bool AEvacEnemyController::HasTargetIn(const AEvacVehicle* Vehicle) const
{
	const AEvacCharacter* Current = GetTarget();
	return IsValid(Current) && IsValid(Vehicle) && Current->GetCurrentVehicle() == Vehicle;
}

void AEvacEnemyController::NoticeDriver(AEvacCharacter* Driver, const FVector& VehicleLocation)
{
	BecomeAlerted(Driver, VehicleLocation, /*bTellOthers=*/true);
}

void AEvacEnemyController::FollowVehicle(const AEvacVehicle* Vehicle, AEvacCharacter* Rider)
{
	const UEvacEnemyDefinition* Type = GetEnemyDefinition();
	if (!IsValid(Vehicle) || !IsValid(Type))
	{
		return;
	}
	if (HasTargetIn(Vehicle))
	{
		SetLastKnownTargetLocation(Vehicle->GetActorLocation());
	}
	else if (!IsValid(GetTarget()) || (!IsTargetVisible() && GetUnseenTime() > Type->SwitchTargetTime))
	{
		// Somebody else was the target for a while, and fell or hid.
		ReplaceTarget(Rider, Vehicle->GetActorLocation(), /*bVisible=*/false);
	}
}

void AEvacEnemyController::LoseVehicle()
{
	if (!IsTargetVisible())
	{
		RestartUnseenTime();
	}
}
