#include "Vehicle/EvacFuelTankComponent.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Evac.h"
#include "EvacGameplayTags.h"
#include "EvacGameState.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionDefinition.h"
#include "Net/UnrealNetwork.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Vehicle/EvacGasCan.h"
#include "Vehicle/EvacVehicle.h"
#include "Vehicle/EvacVehicleDefinition.h"

UEvacFuelTankComponent::UEvacFuelTankComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(true);
}

void UEvacFuelTankComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UEvacFuelTankComponent, FuelBits);
}

void UEvacFuelTankComponent::BeginPlay()
{
	Super::BeginPlay();
	UEvacInteractableComponent* Cap = GetVehicle()->GetFuelCap();
	// The functions are stored in a component of the same vehicle, which never outlives it, so capturing "this" is safe. Every
	// machine calls them, so a prompt shows only when the server would allow the use. Needs an empty tank and a can to pour from.
	// A can that is already pouring counts too: the server asks again when the hold is done, and the can is pouring then.
	Cap->SetUseCondition([this](const AEvacSurvivorCharacter* Character) -> bool
	{
		const AEvacGasCan* GasCan = IsValid(Character) ? Character->GetCarriedGasCan() : nullptr;
		const EEvacGasCanState State = IsValid(GasCan) ? GasCan->GetState() : EEvacGasCanState::Empty;
		const bool bCanPour = State == EEvacGasCanState::Carried || State == EEvacGasCanState::Pouring;
		return !IsFueled() && bCanPour;
	});
	Cap->SetPlainHold([this](const AEvacSurvivorCharacter* Character)
	{
		return IsCapTooHighForAnimation(Character);
	});
	if (GetOwner()->HasAuthority())
	{
		SetFuel(bFueledAtStart ? 1.f : 0.f);
		Cap->OnInteractionStarted.AddDynamic(this, &UEvacFuelTankComponent::OnCapStarted);
		Cap->OnInteractionCanceled.AddDynamic(this, &UEvacFuelTankComponent::OnCapCanceled);
		Cap->OnInteractionCompleted.AddDynamic(this, &UEvacFuelTankComponent::OnCapCompleted);
	}
}

AEvacVehicle* UEvacFuelTankComponent::GetVehicle() const
{
	return CastChecked<AEvacVehicle>(GetOwner());
}

float UEvacFuelTankComponent::GetShare() const
{
	const float Share = static_cast<float>(FuelBits) / MAX_uint8;
	return PouringCan.IsValid() ? FMath::Max(Share, PouringCan->GetFlowShare()) : Share;
}

void UEvacFuelTankComponent::SetFueled(const bool bNewFueled)
{
	if (GetOwner()->HasAuthority())
	{
		SetFuel(bNewFueled ? 1.f : 0.f);
	}
}

void UEvacFuelTankComponent::SetFuel(const float NewFuel)
{
	const bool bHadFuel = IsFueled();
	Fuel = FMath::Clamp(NewFuel, 0.f, 1.f);
	FuelBits = static_cast<uint8>(FMath::CeilToInt32(Fuel * MAX_uint8));
	if (IsFueled() != bHadFuel)
	{
		GetOwner()->ForceNetUpdate();
		OnFuelChanged.Broadcast(IsFueled());
	}
}

void UEvacFuelTankComponent::SetSpending(const bool bNewSpending)
{
	SetComponentTickEnabled(bNewSpending);
}

void UEvacFuelTankComponent::NotePouring(const AEvacGasCan* GasCan)
{
	PouringCan = GasCan;
}

bool UEvacFuelTankComponent::IsCap(const UEvacInteractableComponent* Point) const
{
	return IsValid(Point) && Point == GetVehicle()->GetFuelCap();
}

const UEvacInteractionDefinition* UEvacFuelTankComponent::GetCapDefinition() const
{
	return GetVehicle()->GetFuelCap()->GetDefinition();
}

float UEvacFuelTankComponent::GetFuelAfter(const float FuelBefore, const float WayCm, const float FullTank)
{
	constexpr float CmPerMeter = 100.f;
	return FullTank > 0.f ? FMath::Clamp(FuelBefore - WayCm / (FullTank * CmPerMeter), 0.f, 1.f) : FuelBefore;
}

void UEvacFuelTankComponent::TickComponent(const float DeltaTime, const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacFuelTankComponent::TickComponent);
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const UEvacVehicleDefinition* Definition = GetVehicle()->GetDefinition();
	if (!IsFueled() || !IsValid(Definition))
	{
		return;
	}
	// From the speed rather than the position: a vehicle put back on its trail or its wheels moves without driving.
	SetFuel(GetFuelAfter(Fuel, GetOwner()->GetVelocity().Size() * DeltaTime, Definition->FullTankDistance));
	if (IsFueled())
	{
		return;
	}
	UE_LOG(LogEvac, Log, TEXT("%s: the tank is dry"), *GetOwner()->GetName());
	// There may be no other can, so the one that filled the tank becomes usable again.
	if (AEvacGasCan* GasCan = FilledFrom.Get())
	{
		GasCan->Refill();
	}
}

bool UEvacFuelTankComponent::IsCapTooHighForAnimation(const AEvacSurvivorCharacter* Character) const
{
	const UEvacInteractableComponent* Cap = GetVehicle()->GetFuelCap();
	const UEvacVehicleDefinition* Definition = GetVehicle()->GetDefinition();
	if (!IsValid(Character) || !IsValid(Definition) || !IsValid(Cap->GetDefinition()))
	{
		return false;
	}
	// How far below the cap to look for the floor, cm.
	constexpr float FloorSearchDepth = 400.f;
	// Where a character stands when the animation does the pouring.
	const FVector CapLocation = Cap->GetComponentLocation();
	const float Side = static_cast<float>(Cap->GetSideOf(Character->GetActorLocation()));
	const FVector Out = Cap->GetForwardVector().GetSafeNormal2D() * Side;
	const FVector Spot = CapLocation + Out * Cap->GetDefinition()->UseSpotDistance;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacFuelCapFloor), /*bInTraceComplex=*/false, GetOwner());
	Params.AddIgnoredActor(Character);
	FHitResult Floor;
	if (!GetWorld()->LineTraceSingleByObjectType(Floor, Spot, Spot - FVector(0.f, 0.f, FloorSearchDepth),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return false;
	}
	return CapLocation.Z - Floor.ImpactPoint.Z > Definition->AnimatedPourCapHeight;
}

void UEvacFuelTankComponent::OnCapStarted(AEvacSurvivorCharacter* Character)
{
	const UEvacInteractableComponent* Cap = GetVehicle()->GetFuelCap();
	AEvacGasCan* GasCan = IsValid(Character) ? Character->GetCarriedGasCan() : nullptr;
	const UEvacInteractionDefinition* Interaction = Cap->GetDefinition();
	if (!IsValid(GasCan) || !IsValid(Interaction))
	{
		return;
	}
	// The character stands at the cap's use spot and faces it. The arms bring the spout to the cap itself, whatever its height.
	// With a hold montage the animation does the pouring, and its notify lets go of the can.
	FVector SpotLocation;
	float FacingYaw = Character->GetActorRotation().Yaw;
	Cap->TryGetUseSpot(Character, SpotLocation, FacingYaw);
	const bool bByArms = !Cap->ShouldPlayHoldMontage(Character);
	GasCan->StartPouring(GetVehicle(), Cap->GetComponentLocation(), FacingYaw, Interaction->HoldDuration, bByArms);
}

void UEvacFuelTankComponent::OnCapCanceled(AEvacSurvivorCharacter* Character)
{
	AEvacGasCan* GasCan = IsValid(Character) ? Character->GetCarriedGasCan() : nullptr;
	if (IsValid(GasCan) && GasCan->IsPouredOutByArms())
	{
		// The fuel is already in the tank. Only the arms were still coming down.
		OnCapCompleted(Character);
	}
	else if (IsValid(GasCan))
	{
		GasCan->CancelPouring();
	}
}

void UEvacFuelTankComponent::OnCapCompleted(AEvacSurvivorCharacter* Character)
{
	AEvacGasCan* GasCan = IsValid(Character) ? Character->GetCarriedGasCan() : nullptr;
	if (!IsValid(GasCan) || IsFueled())
	{
		return;
	}
	FilledFrom = GasCan;
	UE_LOG(LogEvac, Log, TEXT("%s: filled up by %s from %s"), *GetOwner()->GetName(), *Character->GetName(), *GasCan->GetName());
	GasCan->FinishPouring();
	AEvacGameState::ReportObjective(this, UE::Evac::GameplayTags::Objective_TankFilled);
	// Filling the tank may start the engine, which is an objective of its own and has to come after the tank.
	SetFuel(1.f);
}
