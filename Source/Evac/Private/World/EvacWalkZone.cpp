#include "World/EvacWalkZone.h"

#include "Components/BoxComponent.h"
#include "World/EvacWalkZoneSubsystem.h"

AEvacWalkZone::AEvacWalkZone()
{
	PrimaryActorTick.bCanEverTick = false;

	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	// About the size of a room, cm. The designer sizes it on the map.
	const FVector DefaultExtent(500.f, 500.f, 300.f);
	Area->SetBoxExtent(DefaultExtent);
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->SetGenerateOverlapEvents(false);
	Area->SetCanEverAffectNavigation(false);
	Area->ShapeColor = FColor(90, 160, 255);
	RootComponent = Area;
}

bool AEvacWalkZone::Contains(const FVector& Point) const
{
	const FVector Local = Area->GetComponentTransform().InverseTransformPosition(Point);
	const FVector Extent = Area->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

void AEvacWalkZone::BeginPlay()
{
	Super::BeginPlay();
	if (UEvacWalkZoneSubsystem* Subsystem = UEvacWalkZoneSubsystem::Get(this))
	{
		Subsystem->AddZone(this);
	}
}

void AEvacWalkZone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UEvacWalkZoneSubsystem* Subsystem = UEvacWalkZoneSubsystem::Get(this))
	{
		Subsystem->RemoveZone(this);
	}
	Super::EndPlay(EndPlayReason);
}
