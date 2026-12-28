#include "UI/Game/EvacGearViewModel.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Combat/EvacGrenadeDefinition.h"
#include "Engine/World.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacInventory.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "GameFramework/PlayerController.h"
#include "Vehicle/EvacFuelTankComponent.h"
#include "Vehicle/EvacRiderComponent.h"
#include "Vehicle/EvacTurretComponent.h"
#include "Vehicle/EvacVehicle.h"

void UEvacGearViewModel::Follow(const APlayerController* Player, AEvacSurvivorCharacter* NewSurvivor)
{
	const APawn* NewPawn = IsValid(Player) ? Player->GetPawn() : nullptr;
	if (IsValid(NewSurvivor) && Survivor == NewSurvivor && Pawn == NewPawn)
	{
		return;
	}
	Unfollow();
	if (!IsValid(NewSurvivor))
	{
		return;
	}
	Survivor = NewSurvivor;
	Pawn = NewPawn;
	NewSurvivor->OnDownChanged.AddUObject(this, &UEvacGearViewModel::OnGearChanged);
	NewSurvivor->OnSurvivorChanged.AddUObject(this, &UEvacGearViewModel::OnGearChanged);
	NewSurvivor->OnGunBlockedChanged.AddUObject(this, &UEvacGearViewModel::OnGearChanged);
	NewSurvivor->OnCarriedGasCanChanged.AddUObject(this, &UEvacGearViewModel::OnGearChanged);
	NewSurvivor->OnGrenadeThrown.AddUObject(this, &UEvacGearViewModel::OnGearChanged);
	NewSurvivor->GetRider()->OnVehicleChanged.AddUObject(this, &UEvacGearViewModel::OnVehicleChanged);
	UEvacEquipmentComponent* Equipment = NewSurvivor->GetEquipment();
	Equipment->OnActiveWeaponChanged.AddUObject(this, &UEvacGearViewModel::OnGearChanged);
	Equipment->OnInventoryChanged.AddUObject(this, &UEvacGearViewModel::OnGearChanged);
	Equipment->OnRoundsChanged.AddUObject(this, &UEvacGearViewModel::OnRoundsChanged);
	FollowVehicle();
	Refresh();
}

void UEvacGearViewModel::Unfollow()
{
	UnfollowVehicle();
	if (AEvacSurvivorCharacter* Followed = Survivor.Get(); IsValid(Followed))
	{
		Followed->OnDownChanged.RemoveAll(this);
		Followed->OnSurvivorChanged.RemoveAll(this);
		Followed->OnGunBlockedChanged.RemoveAll(this);
		Followed->OnCarriedGasCanChanged.RemoveAll(this);
		Followed->OnGrenadeThrown.RemoveAll(this);
		Followed->GetRider()->OnVehicleChanged.RemoveAll(this);
		UEvacEquipmentComponent* Equipment = Followed->GetEquipment();
		Equipment->OnActiveWeaponChanged.RemoveAll(this);
		Equipment->OnInventoryChanged.RemoveAll(this);
		Equipment->OnRoundsChanged.RemoveAll(this);
	}
	Survivor.Reset();
	Pawn.Reset();
}

void UEvacGearViewModel::FollowVehicle()
{
	UnfollowVehicle();
	const AEvacVehicle* NewVehicle = Cast<AEvacVehicle>(Pawn.Get());
	const AEvacSurvivorCharacter* Followed = Survivor.Get();
	if (!IsValid(NewVehicle) && IsValid(Followed))
	{
		NewVehicle = Cast<AEvacVehicle>(Followed->GetCurrentVehicle());
	}
	Vehicle = NewVehicle;
	if (UEvacTurretComponent* Turret = IsValid(NewVehicle) ? NewVehicle->GetTurret() : nullptr; IsValid(Turret))
	{
		Turret->OnGunnerChanged.AddUObject(this, &UEvacGearViewModel::OnGearChanged);
	}
}

void UEvacGearViewModel::UnfollowVehicle()
{
	const AEvacVehicle* OldVehicle = Vehicle.Get();
	if (UEvacTurretComponent* Turret = IsValid(OldVehicle) ? OldVehicle->GetTurret() : nullptr; IsValid(Turret))
	{
		Turret->OnGunnerChanged.RemoveAll(this);
	}
	Vehicle.Reset();
}

void UEvacGearViewModel::Refresh()
{
	const AEvacSurvivorCharacter* Followed = Survivor.Get();
	const UEvacEquipmentComponent* Equipment = IsValid(Followed) ? Followed->GetEquipment() : nullptr;
	if (!IsValid(Equipment))
	{
		return;
	}
	// On a guest the pawn may already be the vehicle before the survivor knows about the seat.
	const bool bSeated = Vehicle.IsValid() || Followed->IsInVehicle();
	const UEvacWeaponDefinition* InHand = Equipment->GetActiveWeapon();
	RefreshRounds();
	SetAmmoVisible(IsValid(InHand) && InHand->IsFirearm() && !bSeated);
	SetWeaponName(IsValid(InHand) ? InHand->DisplayName : FText::GetEmpty());
	SetWeaponVisible(IsValid(InHand) && !bSeated && !Followed->IsDead());
	SetCrosshair(ChooseCrosshair());

	const bool bFree = !bSeated && Followed->HasFreeHands();
	TArray<TObjectPtr<const UEvacWeaponDefinition>> NewPlaces;
	for (int32 Place = 0; Place < FEvacInventory::NumPlaces; ++Place)
	{
		NewPlaces.Add(bFree ? Equipment->GetWeaponAt(Place) : nullptr);
	}
	SetPlaces(NewPlaces);
	SetPlaceInHand(Equipment->GetActivePlace());
	SetHandsFree(bFree);
	RefreshGrenade();
	SetVehicleVisible(Vehicle.IsValid());
}

void UEvacGearViewModel::RefreshRounds()
{
	const AEvacSurvivorCharacter* Followed = Survivor.Get();
	const UEvacEquipmentComponent* Equipment = IsValid(Followed) ? Followed->GetEquipment() : nullptr;
	const UEvacWeaponDefinition* InHand = IsValid(Equipment) ? Equipment->GetActiveWeapon() : nullptr;
	if (IsValid(InHand) && InHand->IsFirearm())
	{
		SetAmmoInMagazine(Equipment->GetMagazineInHand());
		SetAmmoReserve(Equipment->GetSpareRounds(InHand->AmmoType));
	}
}

void UEvacGearViewModel::RefreshGrenade()
{
	const AEvacSurvivorCharacter* Followed = Survivor.Get();
	const UEvacSurvivorDefinition* Definition = IsValid(Followed) ? Followed->GetSurvivor() : nullptr;
	const UEvacGrenadeDefinition* Grenade = IsValid(Definition) ? Definition->Grenade.Get() : nullptr;
	if (!IsValid(Grenade))
	{
		SetGrenadeVisible(false);
		return;
	}
	GrenadeCooldown = Grenade->Cooldown;
	GrenadeReadyTime = Followed->GetLastGrenadeTime() + GrenadeCooldown;
	SetGrenadeVisible(bHandsFree);
}

EEvacCrosshairSource UEvacGearViewModel::ChooseCrosshair() const
{
	const AEvacSurvivorCharacter* Followed = Survivor.Get();
	// A gun blocked by a wall cannot fire, so it has no crosshair.
	if (bAmmoVisible && IsValid(Followed) && !Followed->IsGunBlocked())
	{
		return EEvacCrosshairSource::Weapon;
	}
	const AEvacVehicle* Ridden = Vehicle.Get();
	const UEvacTurretComponent* Turret = IsValid(Ridden) ? Ridden->GetTurret() : nullptr;
	// Do not use FindMannedBy: on a guest the vehicle may get its controller after its driver, and no event fires for that.
	const bool bMansTurret = IsValid(Turret) && IsValid(Followed) && Turret->GetGunner() == Followed;
	return bMansTurret ? EEvacCrosshairSource::Turret : EEvacCrosshairSource::None;
}

bool UEvacGearViewModel::HasAnyWeapon() const
{
	for (const UEvacWeaponDefinition* Weapon : Places)
	{
		if (IsValid(Weapon))
		{
			return true;
		}
	}
	return false;
}

float UEvacGearViewModel::GetGrenadeShare() const
{
	const UWorld* World = GetWorld();
	if (!IsValid(World) || GrenadeCooldown <= 0.f)
	{
		return 1.f;
	}
	const double Left = FMath::Max(0.0, GrenadeReadyTime - World->GetTimeSeconds());
	return 1.f - static_cast<float>(Left) / GrenadeCooldown;
}

float UEvacGearViewModel::GetSpeedKmh() const
{
	const AEvacVehicle* Ridden = Vehicle.Get();
	return IsValid(Ridden) ? FMath::Abs(Ridden->GetForwardSpeedKmh()) : 0.f;
}

float UEvacGearViewModel::GetFuelShare() const
{
	const AEvacVehicle* Ridden = Vehicle.Get();
	return IsValid(Ridden) ? Ridden->GetFuelTank()->GetShare() : 0.f;
}

void UEvacGearViewModel::OnGearChanged()
{
	Refresh();
}

void UEvacGearViewModel::OnRoundsChanged()
{
	RefreshRounds();
}

void UEvacGearViewModel::OnVehicleChanged()
{
	FollowVehicle();
	Refresh();
}
