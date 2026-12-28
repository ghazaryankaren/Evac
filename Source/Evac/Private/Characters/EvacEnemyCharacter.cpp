#include "Characters/EvacEnemyCharacter.h"

#include "AI/EvacEnemyController.h"
#include "AI/EvacEnemyDefinition.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Combat/EvacRagdollComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "Evac.h"
#include "GameFramework/Controller.h"
#include "Perception/AIPerceptionSystem.h"
#include "World/EvacCharacterSubsystem.h"

AEvacEnemyCharacter::AEvacEnemyCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// Set this early, because perception keeps the team that it sees first.
	SetTeam(EEvacTeam::Enemies);
	// The level places some of them, and the waves spawn the others.
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AEvacEnemyController::StaticClass();
	// Enough for an enemy to move smoothly on a client. The default is 100 for each of them.
	constexpr float UpdatesPerSecond = 30.f;
	SetNetUpdateFrequency(UpdatesPerSecond);
}

TArray<AEvacEnemyCharacter*> AEvacEnemyCharacter::FindAll(const UObject* WorldContext)
{
	const UEvacCharacterSubsystem* Characters = UEvacCharacterSubsystem::Get(WorldContext);
	return IsValid(Characters) ? Characters->GetEnemies() : TArray<AEvacEnemyCharacter*>();
}

void AEvacEnemyCharacter::PostInitializeComponents()
{
	// A distant enemy may stay irrelevant to a client for a long time, and until the server's pick arrives it would show the
	// Blueprint's default body.
	if (IsValid(EnemyDefinition) && !HasAuthority() && IsValid(EnemyDefinition->Body))
	{
		SetPlaceholderSurvivor(EnemyDefinition->Body);
	}
	Super::PostInitializeComponents();
	GetRagdoll()->OnFrozen.AddUObject(this, &AEvacEnemyCharacter::OnLyingStill);
}

const UEvacAIDefinition* AEvacEnemyCharacter::GetAIDefinition() const
{
	return EnemyDefinition;
}

void AEvacEnemyCharacter::ApplyRoleDefinition()
{
	if (!IsValid(EnemyDefinition))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: no enemy type is set, it only stands"), *GetName());
		return;
	}
	// The server's pick reaches the clients with the replicated survivor.
	const TArray<TObjectPtr<const UEvacSurvivorDefinition>>& Variants = EnemyDefinition->BodyVariants;
	const UEvacSurvivorDefinition* Look = Variants.Num() > 0 ? Variants[FMath::RandRange(0, Variants.Num() - 1)].Get() : nullptr;
	if (const UEvacSurvivorDefinition* Chosen = IsValid(Look) ? Look : EnemyDefinition->Body.Get())
	{
		SetSurvivor(Chosen);
	}
	else
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: enemy type %s has no body, it keeps %s"), *GetName(), *GetNameSafe(EnemyDefinition),
			*GetNameSafe(GetSurvivor()));
	}
	if (const UEvacWeaponDefinition* Weapon = EnemyDefinition->Weapon)
	{
		GetEquipment()->TakeWeapon(Weapon);
		GetEquipment()->RequestWeapon(Weapon->Slot);
	}
}

void AEvacEnemyCharacter::NotifyGoingDown()
{
	if (IsValid(EnemyDefinition) && EnemyDefinition->bDropsWeapon)
	{
		GetEquipment()->DropWeaponsAsLoot(EnemyDefinition->LootRounds);
	}
	Super::NotifyGoingDown();
}

void AEvacEnemyCharacter::NotifyDied(AActor* Killer)
{
	Super::NotifyDied(Killer);
	if (AEvacSurvivorCharacter* Shooter = Cast<AEvacSurvivorCharacter>(Killer); IsValid(Shooter))
	{
		Shooter->AddKill();
	}
	// A dead enemy never gets up, so no one's sight has to test it anymore.
	if (UAIPerceptionSystem* Perception = UAIPerceptionSystem::GetCurrent(GetWorld()))
	{
		Perception->UnregisterSource(*this);
	}
}

void AEvacEnemyCharacter::GoDown(UAnimInstance* BodyAnimation, UAnimMontage* DeathMontage)
{
	Super::GoDown(BodyAnimation, DeathMontage);
	// Every machine lets the body fall with its own physics. If it died before this player came, they first see it lying, see
	// OnLyingStill.
	if (!HasAuthority() && GetRagdoll()->IsRagdolling() && !WasHitJustNow())
	{
		SetActorHiddenInGame(true);
	}
}

void AEvacEnemyCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	// A body that did not fall as a ragdoll.
	if (IsDead())
	{
		OnLyingStill();
	}
}

void AEvacEnemyCharacter::OnLyingStill()
{
	SetActorTickEnabled(false);
	TInlineComponentArray<UActorComponent*> Parts(this);
	for (UActorComponent* Part : Parts)
	{
		// Meshes keep ticking: they still pick their level of detail, and one that fell without a ragdoll plays its montage to
		// the end.
		if (!Part->IsA<USkinnedMeshComponent>())
		{
			Part->SetComponentTickEnabled(false);
		}
	}
	if (!HasAuthority())
	{
		SetActorHiddenInGame(false);
		return;
	}
	if (IsValid(GetController()))
	{
		GetController()->SetActorTickEnabled(false);
	}
	SetNetDormancy(DORM_DormantAll);
}
