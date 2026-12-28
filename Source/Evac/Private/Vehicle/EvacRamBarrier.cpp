#include "Vehicle/EvacRamBarrier.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Evac.h"
#include "EvacGameState.h"
#include "EvacWorldHelpers.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Vehicle/EvacVehicle.h"

namespace EvacRam
{
	/** The fence is thin, so the box that stops vehicles is at least this deep on each side of it, cm. */
	constexpr float MinHalfDepth = 30.f;

	/** The panels have come to rest this long after the break, s. */
	constexpr float FreezeAfter = 6.f;

	constexpr float PanelUpSpeed = 250.f;

	/** Panels tip over away from the vehicle and spin on the spot, every other one in the opposite direction. */
	constexpr float PanelTipSpeed = 180.f;
	constexpr float PanelTurnSpeed = 90.f;

	/** A panel that is laid down without physics turns by this angle. */
	constexpr float PanelLaidAngle = 85.f;

	/** A break older than this is not shown, s: its panels just lie. */
	constexpr double NewsAge = 2.5;
}

AEvacRamBarrier::AEvacRamBarrier()
{
	bReplicates = true;
	NetDormancy = DORM_Initial;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Blocker = CreateDefaultSubobject<UBoxComponent>(TEXT("Blocker"));
	Blocker->SetupAttachment(GetRootComponent());
	// BuildPanels fits the box to the panels. This size is for a fence without any.
	Blocker->SetBoxExtent(FVector(EvacRam::MinHalfDepth, 400.f, 150.f));
	Blocker->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	// Lets cameras through, because a fence is see-through. Still blocks navigation.
	Blocker->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Blocker->SetCanEverAffectNavigation(true);
}

void AEvacRamBarrier::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvacRamBarrier, bBroken);
	DOREPLIFETIME(AEvacRamBarrier, BreakDirection);
	DOREPLIFETIME(AEvacRamBarrier, BrokenAt);
}

void AEvacRamBarrier::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// Shows the panels and the box to the level designer while placing the fence.
	BuildPanels();
}

void AEvacRamBarrier::BeginPlay()
{
	Super::BeginPlay();
	if (!IsValid(PanelMesh))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: no panel mesh, the fence stops everybody and nobody sees it"), *GetName());
	}
	if (Panels.IsEmpty())
	{
		BuildPanels();
	}
	if (bBroken)
	{
		ApplyBroken();
	}
	SetActorTickEnabled(HasAuthority() && !bBroken);
}

void AEvacRamBarrier::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(FreezeTimerHandle);
	Super::EndPlay(EndPlayReason);
}

void AEvacRamBarrier::BuildPanels()
{
	for (UStaticMeshComponent* Panel : Panels)
	{
		if (IsValid(Panel))
		{
			Panel->DestroyComponent();
		}
	}
	Panels.Reset();
	if (!IsValid(PanelMesh))
	{
		return;
	}

	FBox Around(ForceInit);
	for (int32 Index = 0; Index < PanelCount; ++Index)
	{
		UStaticMeshComponent* Panel = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		Panel->SetupAttachment(GetRootComponent());
		Panel->SetStaticMesh(PanelMesh);
		FTransform Place = PanelOffset;
		Place.AddToTranslation(PanelStep * Index);
		Panel->SetRelativeTransform(Place);
		// The box does the blocking while the fence stands, and fallen panels collide with nothing that matters to gameplay.
		Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Panel->SetCanEverAffectNavigation(false);
		Panel->RegisterComponent();
		Panels.Add(Panel);
		Around += PanelMesh->GetBoundingBox().TransformBy(Place);
	}

	FVector Extent = Around.GetExtent();
	Extent.X = FMath::Max(Extent.X, EvacRam::MinHalfDepth);
	Blocker->SetRelativeLocation(Around.GetCenter());
	Blocker->SetBoxExtent(Extent);
}

void AEvacRamBarrier::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || bBroken)
	{
		SetActorTickEnabled(false);
		return;
	}

	// A vehicle in front of or behind the fence, fast enough and driving into it.
	const FVector Extent = Blocker->GetScaledBoxExtent() + FVector(SensorDepth, 0.f, 0.f);
	TArray<FOverlapResult> Found;
	GetWorld()->OverlapMultiByObjectType(Found, Blocker->GetComponentLocation(), Blocker->GetComponentQuat(),
		FCollisionObjectQueryParams(ECC_Vehicle), FCollisionShape::MakeBox(Extent));
	const FVector Across = GetActorForwardVector();
	for (const FOverlapResult& Overlap : Found)
	{
		const AEvacVehicle* Vehicle = Cast<AEvacVehicle>(Overlap.GetActor());
		if (!IsValid(Vehicle))
		{
			continue;
		}
		const FVector Velocity = Vehicle->GetVelocity();
		const float Speed = Velocity.Size() * UE::Evac::CmPerSecondToKmh;
		const float SpeedAcross = FVector::DotProduct(Velocity, Across) * UE::Evac::CmPerSecondToKmh;
		if (ShouldBreakAt(Speed, SpeedAcross, BreakSpeed))
		{
			UE_LOG(LogEvac, Log, TEXT("%s: broken through by %s at %.0f km/h, %.0f across"), *GetName(), *Vehicle->GetName(), Speed,
				FMath::Abs(SpeedAcross));
			Break(SpeedAcross >= 0.f ? Across : -Across);
			return;
		}
	}
}

void AEvacRamBarrier::Break(const FVector& Direction)
{
	if (bBroken)
	{
		return;
	}
	FlushNetDormancy();
	bBroken = true;
	BreakDirection = Direction.GetSafeNormal();
	BrokenAt = UE::Evac::GetServerTime(GetWorld());
	ForceNetUpdate();
	ApplyBroken();
	SetActorTickEnabled(false);
	AEvacGameState::ReportObjective(this, BrokenEvent);
}

void AEvacRamBarrier::OnRep_Broken()
{
	// Before BeginPlay there are no panels to throw, and BeginPlay applies the state itself.
	if (bBroken && HasActorBegunPlay())
	{
		ApplyBroken();
	}
}

void AEvacRamBarrier::ApplyBroken()
{
	if (bAppliedBroken)
	{
		return;
	}
	bAppliedBroken = true;

	Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Blocker->SetCanEverAffectNavigation(false);

	const bool bSeen = UE::Evac::IsNews(GetWorld(), BrokenAt, EvacRam::NewsAge);
	for (int32 Index = 0; Index < Panels.Num(); ++Index)
	{
		if (!IsValid(Panels[Index]))
		{
			continue;
		}
		if (bSeen)
		{
			ThrowPanel(Panels[Index], Index);
		}
		else
		{
			LayPanel(Panels[Index]);
		}
	}
	if (bSeen)
	{
		GetWorldTimerManager().SetTimer(FreezeTimerHandle, this, &AEvacRamBarrier::FreezePanels, EvacRam::FreezeAfter, /*InbLoop=*/false);
	}
}

void AEvacRamBarrier::ThrowPanel(UStaticMeshComponent* Panel, const int32 Index) const
{
	if (!IsValid(Panel))
	{
		return;
	}
	Panel->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	Panel->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Panel->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
	// Wheels find the ground with traces on WorldDynamic. If panels responded to them, they would count as ground, and a slow
	// vehicle would get stuck on them.
	Panel->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore);
	Panel->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Panel->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	// Ragdolls too: one lying halfway on a panel would creep along it forever.
	Panel->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
	Panel->SetSimulatePhysics(true);
	if (!Panel->IsSimulatingPhysics())
	{
		// A mesh without simple collision has no physics.
		LayPanel(Panel);
		return;
	}
	// Away from the vehicle and a little up, each spinning in its own direction.
	const FVector Away = FVector(BreakDirection).GetSafeNormal();
	Panel->SetPhysicsLinearVelocity(Away * PanelLaunchSpeed + FVector(0.f, 0.f, EvacRam::PanelUpSpeed));
	const float Turn = Index % 2 == 0 ? EvacRam::PanelTurnSpeed : -EvacRam::PanelTurnSpeed;
	const FVector TipAxis = FVector::CrossProduct(FVector::UpVector, Away);
	Panel->SetPhysicsAngularVelocityInDegrees(TipAxis * EvacRam::PanelTipSpeed + FVector(0.f, 0.f, Turn));
}

void AEvacRamBarrier::LayPanel(UStaticMeshComponent* Panel) const
{
	if (!IsValid(Panel))
	{
		return;
	}
	Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const FVector Axis = FVector::CrossProduct(FVector::UpVector, FVector(BreakDirection)).GetSafeNormal();
	Panel->SetWorldRotation(FQuat(Axis, FMath::DegreesToRadians(EvacRam::PanelLaidAngle)) * Panel->GetComponentQuat());
}

void AEvacRamBarrier::FreezePanels()
{
	for (UStaticMeshComponent* Panel : Panels)
	{
		if (IsValid(Panel))
		{
			Panel->SetSimulatePhysics(false);
			Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
}
