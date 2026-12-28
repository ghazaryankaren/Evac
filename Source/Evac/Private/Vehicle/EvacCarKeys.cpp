#include "Vehicle/EvacCarKeys.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Evac.h"
#include "EvacGameplayTags.h"
#include "EvacGameState.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Vehicle/EvacVehicle.h"
#include "Vehicle/EvacVehicleLockComponent.h"
#include "World/EvacPushable.h"

AEvacCarKeys::AEvacCarKeys()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	NetDormancy = DORM_Initial;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(GetRootComponent());
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	// Slightly above the floor, so that the line of sight to the prompt does not end in the ground.
	constexpr float PromptHeight = 12.f;
	Interactable = CreateDefaultSubobject<UEvacInteractableComponent>(TEXT("Interactable"));
	Interactable->SetupAttachment(GetRootComponent());
	Interactable->SetRelativeLocation(FVector(0.f, 0.f, PromptHeight));
	Interactable->SetMarkedAtSpot(true);
}

void AEvacCarKeys::BeginPlay()
{
	Super::BeginPlay();
	// Stored in this actor's own component, which never outlives it, so capturing "this" is safe.
	Interactable->SetUseCondition([this](const AEvacSurvivorCharacter* Character)
	{
		return IsValid(Character) && !Character->IsBot() && !IsCovered();
	});
	if (HasAuthority())
	{
		Interactable->OnInteractionCompleted.AddDynamic(this, &AEvacCarKeys::OnTaken);
		if (IsValid(Vehicle))
		{
			Vehicle->GetLock()->LockForKeys();
		}
		else
		{
			UE_LOG(LogEvac, Warning, TEXT("%s: the keys of no vehicle, taking them does nothing"), *GetName());
		}
	}
}

bool AEvacCarKeys::IsCovered() const
{
	return IsValid(Cover) && Cover->IsCovering(GetActorLocation());
}

void AEvacCarKeys::OnTaken(AEvacSurvivorCharacter* Character)
{
	if (!IsValid(Vehicle) || !IsValid(Character))
	{
		return;
	}
	Vehicle->GetLock()->GiveKeys(Character);
	AEvacGameState::ReportObjective(this, UE::Evac::GameplayTags::Objective_KeysTaken);
	Destroy();
}
