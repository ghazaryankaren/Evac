#include "Equipment/EvacAmmoPickup.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacInventory.h"
#include "Evac.h"
#include "EvacUIText.h"
#include "Interaction/EvacInteractableComponent.h"

AEvacAmmoPickup::AEvacAmmoPickup()
{
	bReplicates = true;
	NetDormancy = DORM_Initial;
	PrimaryActorTick.bCanEverTick = false;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(GetRootComponent());
	// Traces hit it, because the prompt checks for that. It does not block feet or the camera boom.
	Mesh->SetCollisionProfileName(TEXT("IgnoreOnlyPawn"));
	Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Mesh->SetCanEverAffectNavigation(false);

	Interactable = CreateDefaultSubobject<UEvacInteractableComponent>(TEXT("Interactable"));
	Interactable->SetupAttachment(GetRootComponent());
	// Height of the prompt above the bottom of the box, cm.
	constexpr float PromptHeight = 15.f;
	Interactable->SetRelativeLocation(FVector(0.f, 0.f, PromptHeight));
	// Checked by the prompt on the player's machine and again by the server.
	Interactable->SetUseCondition([](const AEvacSurvivorCharacter* Character)
	{
		return CanTake(Character);
	});
	// With full ammo the prompt says so instead of disappearing. Without a firearm there is no prompt.
	Interactable->SetRefusalText([](const AEvacSurvivorCharacter* Character)
	{
		return IsAmmoFull(Character) ? UE_EVAC_UI_TEXT("Prompt.AmmoFull") : FText::GetEmpty();
	});
}

bool AEvacAmmoPickup::IsAmmoFull(const AEvacSurvivorCharacter* Character)
{
	const UEvacEquipmentComponent* Equipment = IsValid(Character) ? Character->GetEquipment() : nullptr;
	return IsValid(Equipment) && FEvacInventoryRules::IsAmmoFull(Equipment->GetInventory());
}

void AEvacAmmoPickup::BeginPlay()
{
	Super::BeginPlay();
	// Set again here, because the boxes on the map are Blueprint instances and may be saved with other responses.
	Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	if (HasAuthority())
	{
		Interactable->OnInteractionCompleted.AddDynamic(this, &AEvacAmmoPickup::OnInteractionCompleted);
	}
}

bool AEvacAmmoPickup::CanTake(const AEvacSurvivorCharacter* Character)
{
	const UEvacEquipmentComponent* Equipment = IsValid(Character) ? Character->GetEquipment() : nullptr;
	if (!IsValid(Equipment))
	{
		return false;
	}
	const FEvacInventory Inventory = Equipment->GetInventory();
	return FEvacInventoryRules::HasFirearm(Inventory) && !FEvacInventoryRules::IsAmmoFull(Inventory);
}

void AEvacAmmoPickup::OnInteractionCompleted(AEvacSurvivorCharacter* Character)
{
	if (!CanTake(Character))
	{
		return;
	}
	Character->GetEquipment()->TakeAmmoBox();
	UE_LOG(LogEvac, Log, TEXT("%s took the ammo box %s"), *Character->GetName(), *GetName());
	Destroy();
}
