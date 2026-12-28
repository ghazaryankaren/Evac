#include "World/EvacCheckpoint.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EvacGameMode.h"
#include "EvacGameState.h"
#include "Match/EvacReturnComponent.h"

AEvacCheckpoint::AEvacCheckpoint()
{
	PrimaryActorTick.bCanEverTick = false;

	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	Area->SetBoxExtent(FVector(300.f, 300.f, 200.f));
	Area->SetCollisionProfileName(TEXT("Trigger"));
	RootComponent = Area;

	FirstSpot = CreateDefaultSubobject<UArrowComponent>(TEXT("FirstSpot"));
	FirstSpot->SetupAttachment(Area);
	FirstSpot->SetRelativeLocation(FVector(0.f, -100.f, -200.f));

	SecondSpot = CreateDefaultSubobject<UArrowComponent>(TEXT("SecondSpot"));
	SecondSpot->SetupAttachment(Area);
	SecondSpot->SetRelativeLocation(FVector(0.f, 100.f, -200.f));
}

void AEvacCheckpoint::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		Area->OnComponentBeginOverlap.AddDynamic(this, &AEvacCheckpoint::OnOverlap);
	}
}

TArray<FTransform> AEvacCheckpoint::GetSpawnTransforms() const
{
	// The center of a standing character above the arrows, which lie on the floor, cm.
	constexpr float StandingHeight = 100.f;
	TArray<FTransform> Spots;
	for (const UArrowComponent* Spot : { FirstSpot.Get(), SecondSpot.Get() })
	{
		FTransform Transform = Spot->GetComponentTransform();
		Transform.SetScale3D(FVector::OneVector);
		Transform.AddToTranslation(FVector(0.f, 0.f, StandingHeight));
		Spots.Add(Transform);
	}
	return Spots;
}

void AEvacCheckpoint::OnOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const AEvacSurvivorCharacter* Survivor = Cast<AEvacSurvivorCharacter>(OtherActor);
	if (!IsValid(Survivor) || Survivor->IsDead())
	{
		return;
	}
	if (AEvacGameMode* GameMode = GetWorld()->GetAuthGameMode<AEvacGameMode>())
	{
		GameMode->GetReturnComponent()->OnCheckpointReached(this);
	}
	AEvacGameState::ReportObjective(this, ReachedEvent);
}
