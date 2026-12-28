#include "Interaction/EvacInteractableComponent.h"

#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/World.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Evac.h"
#include "Interaction/EvacInteractionDefinition.h"
#include "Interaction/EvacInteractionSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "Vehicle/EvacVehicle.h"

UEvacInteractableComponent::UEvacInteractableComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;
}

void UEvacInteractableComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UEvacInteractionSubsystem* Subsystem = UEvacInteractionSubsystem::Get(this))
	{
		Subsystem->Register(this);
	}
}

void UEvacInteractableComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UEvacInteractionSubsystem* Subsystem = UEvacInteractionSubsystem::Get(this))
	{
		Subsystem->Unregister(this);
	}
	Super::EndPlay(EndPlayReason);
}

void UEvacInteractableComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UEvacInteractableComponent, bInteractionEnabled);
	DOREPLIFETIME(UEvacInteractableComponent, CurrentUser);
	DOREPLIFETIME(UEvacInteractableComponent, HoldShareDone);
}

void UEvacInteractableComponent::SetInteractionEnabled(const bool bEnabled)
{
	WakeOwner();
	bInteractionEnabled = bEnabled;
}

void UEvacInteractableComponent::SetHoldShareDone(const float Share)
{
	WakeOwner();
	HoldShareDone = Share;
}

void UEvacInteractableComponent::SetCurrentUser(AEvacSurvivorCharacter* Character)
{
	if (CurrentUser == Character)
	{
		return;
	}
	WakeOwner();
	CurrentUser = Character;
	TellUserChanged();
}

void UEvacInteractableComponent::TellUserChanged() const
{
	UE_LOG(LogEvac, Verbose, TEXT("Event: OnUserChanged %s %s"), *GetNameSafe(GetOwner()), *GetNameSafe(CurrentUser));
	OnUserChanged.Broadcast();
}

void UEvacInteractableComponent::WakeOwner() const
{
	if (AActor* Owner = GetOwner(); IsValid(Owner))
	{
		Owner->FlushNetDormancy();
	}
}

bool UEvacInteractableComponent::IsAvailableTo(const AEvacSurvivorCharacter* Character) const
{
	const bool bFree = !IsValid(CurrentUser) || CurrentUser == Character;
	return IsValid(Definition) && bInteractionEnabled && bFree && (!UseCondition || UseCondition(Character));
}

bool UEvacInteractableComponent::ShouldPlayHoldMontage(const AEvacSurvivorCharacter* Character) const
{
	return IsValid(Definition) && IsValid(Definition->HoldMontage) && (!PlainHold || !PlainHold(Character));
}

float UEvacInteractableComponent::GetHoldTimeFor(const AEvacSurvivorCharacter* Character) const
{
	if (!IsValid(Definition))
	{
		return 0.f;
	}
	return ShouldPlayHoldMontage(Character) ? Definition->GetHoldTime() : Definition->HoldDuration;
}

FText UEvacInteractableComponent::GetActionTextFor(const AEvacSurvivorCharacter* Character) const
{
	const FText Own = ActionOverride ? ActionOverride(Character) : FText::GetEmpty();
	const bool bUseOwn = !Own.IsEmpty() || !IsValid(Definition);
	return bUseOwn ? Own : Definition->ActionText;
}

FText UEvacInteractableComponent::GetRefusalFor(const AEvacSurvivorCharacter* Character) const
{
	const bool bTaken = IsValid(CurrentUser) && CurrentUser != Character;
	if (!IsValid(Definition) || !bInteractionEnabled || bTaken || !UseCondition || !RefusalText || UseCondition(Character))
	{
		return FText::GetEmpty();
	}
	return RefusalText(Character);
}

bool UEvacInteractableComponent::IsInRange(const AEvacSurvivorCharacter* Character, const float Tolerance /*= 0.f*/) const
{
	if (!IsValid(Character) || !IsValid(Definition))
	{
		return false;
	}
	const float MaxDistance = Definition->Range + Tolerance;
	return FVector::DistSquared(Character->GetActorLocation(), GetComponentLocation()) <= FMath::Square(MaxDistance);
}

int32 UEvacInteractableComponent::GetSideOf(const FVector& Location) const
{
	const FVector Forward = GetForwardVector().GetSafeNormal2D();
	return FVector::DotProduct(Location - GetComponentLocation(), Forward) >= 0.f ? 1 : -1;
}

bool UEvacInteractableComponent::TryGetUseSpot(const AEvacSurvivorCharacter* InCharacter, FVector& OutLocation, float& OutYaw) const
{
	if (!IsValid(InCharacter) || !IsValid(Definition) || !Definition->HasUseSpot())
	{
		return false;
	}
	const FVector Forward = GetForwardVector().GetSafeNormal2D();
	const float Side = bOneSided ? 1.f : static_cast<float>(GetSideOf(InCharacter->GetActorLocation()));
	const FVector Facing = -Forward * Side;
	const FVector Right(-Facing.Y, Facing.X, 0.f);
	const bool bPlain = PlainHold && PlainHold(InCharacter);
	const float Ahead = bPlain ? Definition->PlainUseSpotDistance : Definition->UseSpotDistance;
	const float Aside = bPlain ? 0.f : Definition->UseSpotSideOffset;
	OutLocation = GetComponentLocation() + Forward * (Side * Ahead) + Right * Aside;
	OutLocation.Z = InCharacter->GetActorLocation().Z;
	OutYaw = Facing.Rotation().Yaw;
	return true;
}

TArray<FVector2D> UEvacInteractableComponent::FindWayRound(const FVector2D& From, const float SpotDistance, const float Aside)
{
	// In front of the target, at least this share of the way out to the spot, the path goes straight there.
	constexpr float FrontShare = 0.6f;
	if (From.X >= SpotDistance * FrontShare || SpotDistance <= 0.f)
	{
		return {};
	}
	TArray<FVector2D> Way;
	const double Side = From.Y >= 0.0 ? 1.0 : -1.0;
	const double Clear = FMath::Max(FMath::Abs(From.Y), static_cast<double>(Aside)) * Side;
	// This close to the clear line no sidestep is needed, cm.
	constexpr float AlmostClear = 8.f;
	if (FMath::Abs(From.Y) < Aside - AlmostClear)
	{
		// Behind the target, step out to the side first.
		Way.Add(FVector2D(From.X, Clear));
	}
	Way.Add(FVector2D(SpotDistance, Clear));
	return Way;
}

TArray<FVector> UEvacInteractableComponent::GetWayRound(const AEvacSurvivorCharacter* Character) const
{
	TArray<FVector> Way;
	if (!bOneSided || !IsValid(Character) || !IsValid(Definition) || !Definition->HasUseSpot())
	{
		return Way;
	}
	const FVector Forward = GetForwardVector().GetSafeNormal2D();
	const FVector Right(-Forward.Y, Forward.X, 0.f);
	const FVector From = Character->GetActorLocation() - GetComponentLocation();
	for (const FVector2D& Corner : FindWayRound(FVector2D(From | Forward, From | Right), Definition->UseSpotDistance, RoundBy))
	{
		FVector Point = GetComponentLocation() + Forward * Corner.X + Right * Corner.Y;
		Point.Z = Character->GetActorLocation().Z;
		Way.Add(Point);
	}
	return Way;
}

bool UEvacInteractableComponent::CanBeUsedFromHere(const AEvacSurvivorCharacter* Character) const
{
	FVector Spot;
	float Yaw = 0.f;
	// Within this distance of the use spot the target is in reach, cm.
	constexpr float NearSpot = 60.f;
	return !bOneSided || !TryGetUseSpot(Character, Spot, Yaw) || FVector::Dist2D(Spot, Character->GetActorLocation()) < NearSpot;
}

bool UEvacInteractableComponent::IsVisibleFrom(const FVector& ViewLocation, const AActor* Viewer) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacInteractableVisibility), /*bInTraceComplex=*/false, Viewer);
	// Characters do not hide a target: a teammate standing right at the door must not make it refuse.
	FCollisionResponseParams Responses(ECR_Block);
	Responses.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);

	FHitResult Hit;
	bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, GetComponentLocation(), ECC_Visibility, Params, Responses);
	// A body that fell next to a vehicle may lie half under it: the chassis hides the chest from view, but a hand can still reach
	// under.
	const bool bUnderVehicle = bBlocked && GetOwner()->IsA<AEvacSurvivorCharacter>() && IsValid(Cast<AEvacVehicle>(Hit.GetActor()));
	if (bUnderVehicle)
	{
		Params.AddIgnoredActor(Hit.GetActor());
		bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, GetComponentLocation(), ECC_Visibility, Params, Responses);
	}
	return !bBlocked || Hit.GetActor() == GetOwner();
}

bool UEvacInteractableComponent::CanBeUsedBy(const AEvacSurvivorCharacter* Character) const
{
	if (!IsValid(Character) || !IsAvailableTo(Character) || !IsInRange(Character, ServerRangeTolerance))
	{
		return false;
	}

	// The server has no camera for a remote player, so it checks from the character's eyes.
	FVector EyeLocation;
	FRotator EyeRotation;
	Character->GetActorEyesViewPoint(EyeLocation, EyeRotation);
	return IsVisibleFrom(EyeLocation, Character);
}

void UEvacInteractableComponent::LetPass(AEvacSurvivorCharacter* Character, const bool bPass) const
{
	if (IsValid(Character) && IsValid(Definition) && Definition->HasUseSpot())
	{
		Character->GetEvacMovement()->SetPassesTeammates(this, bPass);
	}
}

void UEvacInteractableComponent::OnRep_CurrentUser(AEvacSurvivorCharacter* Before)
{
	// The user's own machine and the server know it from the ability. This is for the other player's machine, whose survivor may
	// be standing on the spot.
	if (Before != CurrentUser)
	{
		LetPass(Before, /*bPass=*/false);
		LetPass(CurrentUser, /*bPass=*/true);
		TellUserChanged();
	}
}

void UEvacInteractableComponent::BeginUse(AEvacSurvivorCharacter* Character)
{
	SetCurrentUser(Character);
	bHoldRunning = false;
	if (IsValid(Definition) && Definition->bFreesHands && IsValid(Character))
	{
		Character->GetEquipment()->PutWeaponAway();
	}
	UE_LOG(LogEvac, Verbose, TEXT("%s: %s begins to use it"), *GetNameSafe(GetOwner()), *GetNameSafe(Character));
	OnInteractionStarted.Broadcast(Character);
}

void UEvacInteractableComponent::CancelUse(AEvacSurvivorCharacter* Character)
{
	if (CurrentUser == Character)
	{
		SetCurrentUser(nullptr);
	}
	if (IsValid(Definition) && Definition->bFreesHands && IsValid(Character))
	{
		Character->GetEquipment()->TakeWeaponBack();
	}
	UE_LOG(LogEvac, Verbose, TEXT("%s: %s stops before the end"), *GetNameSafe(GetOwner()), *GetNameSafe(Character));
	OnInteractionCanceled.Broadcast(Character);
}

void UEvacInteractableComponent::CompleteUse(AEvacSurvivorCharacter* Character)
{
	if (CurrentUser == Character)
	{
		SetCurrentUser(nullptr);
	}
	if (IsValid(Definition) && Definition->bFreesHands && IsValid(Character))
	{
		Character->GetEquipment()->TakeWeaponBack();
	}
	UE_LOG(LogEvac, Verbose, TEXT("%s: %s has used it"), *GetNameSafe(GetOwner()), *GetNameSafe(Character));
	OnInteractionCompleted.Broadcast(Character);
}

bool UEvacInteractableComponent::IsHoldRunning() const
{
	return bHoldRunning && IsValid(CurrentUser);
}
