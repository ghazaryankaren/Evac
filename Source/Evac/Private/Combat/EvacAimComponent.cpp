#include "Combat/EvacAimComponent.h"

#include "AbilitySystemComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/World.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "EvacGameplayTags.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"

UEvacAimComponent::UEvacAimComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UEvacAimComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(UEvacAimComponent, bAimingDownSights, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(UEvacAimComponent, LeanSide, COND_SkipOwner);
}

void UEvacAimComponent::BeginPlay()
{
	Super::BeginPlay();
	// The spread depends on the speed that the survivor has in this frame.
	AddTickPrerequisiteActor(GetOwner());
}

AEvacSurvivorCharacter* UEvacAimComponent::GetOwningSurvivor() const
{
	return CastChecked<AEvacSurvivorCharacter>(GetOwner());
}

void UEvacAimComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	const UCharacterMovementComponent* Movement = Survivor->GetCharacterMovement();
	const UEvacEquipmentComponent* Equipment = Survivor->GetEquipment();
	FEvacSpreadState::FStance Stance;
	Stance.bAiming = IsAimingDownSights();
	Stance.bInAir = Movement->IsFalling();
	Stance.MoveShare = Survivor->GetVelocity().Size2D() / FMath::Max(1.f, Movement->MaxWalkSpeed);
	const bool bFirearm = Equipment->IsArmedWith(EEvacWeaponSlot::Firearm);
	Spread.Tick(bFirearm ? Equipment->GetActiveWeapon() : nullptr, Stance, DeltaTime);
}

void UEvacAimComponent::SetAimingDownSights(const bool bInAiming)
{
	if (GetOwner()->HasAuthority() && bAimingDownSights != bInAiming)
	{
		bAimingDownSights = bInAiming;
		GetOwner()->ForceNetUpdate();
	}
}

bool UEvacAimComponent::IsAimingDownSights() const
{
	const UAbilitySystemComponent* Abilities = GetOwningSurvivor()->GetAbilitySystemComponent();
	return bAimingDownSights || (IsValid(Abilities) && Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Aiming));
}

void UEvacAimComponent::SetLean(const int32 Side)
{
	if (LeanSide == Side)
	{
		return;
	}
	LeanSide = static_cast<int8>(Side);
	if (!GetOwner()->HasAuthority())
	{
		ServerSetLean(LeanSide);
	}
}

void UEvacAimComponent::ServerSetLean_Implementation(int8 Side)
{
	LeanSide = static_cast<int8>(FMath::Clamp<int32>(Side, -1, 1));
}

void UEvacAimComponent::ForgetLean()
{
	LeanSide = 0;
}

bool UEvacAimComponent::TryGetSpread(float& OutDegrees) const
{
	const AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	const UEvacWeaponDefinition* Weapon = Survivor->GetEquipment()->GetActiveWeapon();
	if (!IsValid(Weapon) || Weapon->Slot != EEvacWeaponSlot::Firearm || Survivor->HasAIDefinition())
	{
		return false;
	}
	OutDegrees = Spread.GetAngle(Weapon) * (Survivor->bIsCrouched ? CrouchSpreadShare : 1.f);
	return true;
}

float UEvacAimComponent::GetCrosshairSpread() const
{
	const UEvacWeaponDefinition* Weapon = GetOwningSurvivor()->GetEquipment()->GetActiveWeapon();
	return GetOwningSurvivor()->GetShotSpread() + (IsValid(Weapon) ? Weapon->GetPelletCone() : 0.f);
}

void UEvacAimComponent::NoteShotFired()
{
	const UEvacWeaponDefinition* Weapon = GetOwningSurvivor()->GetEquipment()->GetActiveWeapon();
	if (IsValid(Weapon) && !GetOwningSurvivor()->HasAIDefinition())
	{
		Spread.AddShot(Weapon);
	}
}

void UEvacAimComponent::NoteShotOnServer()
{
	LastShotTime = GetWorld()->GetTimeSeconds();
}

void UEvacAimComponent::NoteMoveOnServer()
{
	PastAims.Add(FEvacAimHistory::MakeSample(GetOwningSurvivor()));
}

TConstArrayView<FEvacAimHistory::FSample> UEvacAimComponent::GetPastAims() const
{
	return PastAims.GetRecent(GetWorld()->GetTimeSeconds());
}

bool UEvacAimComponent::IsHeadDown() const
{
	const AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	const bool bShotLately = GetWorld()->GetTimeSeconds() - LastShotTime <= HeadUpAfterShot;
	return Survivor->bIsCrouched && !Survivor->IsInVehicle() && !IsAimingDownSights() && !bShotLately;
}
