#include "Combat/EvacSpreadState.h"

#include "Equipment/EvacWeaponDefinition.h"

void FEvacSpreadState::Tick(const UEvacWeaponDefinition* Weapon, const FStance& Stance, const float DeltaSeconds)
{
	if (!IsValid(Weapon))
	{
		*this = FEvacSpreadState();
		return;
	}
	if (LastWeapon.Get() != Weapon)
	{
		*this = FEvacSpreadState();
		LastWeapon = Weapon;
	}
	const float WantedBase = Stance.bAiming ? Weapon->AimSpread : Weapon->HipSpread;
	Base = Base < 0.f ? WantedBase : FMath::FInterpTo(Base, WantedBase, DeltaSeconds, Weapon->SpreadFollowSpeed);

	const float Share = Stance.bInAir ? 1.f : FMath::Clamp(Stance.MoveShare, 0.f, 1.f);
	const float WantedMovement = Share * (Stance.bAiming ? Weapon->AimMoveSpread : Weapon->MoveSpread);
	Movement = FMath::FInterpTo(Movement, WantedMovement, DeltaSeconds, Weapon->SpreadFollowSpeed);

	Bloom = FMath::Max(0.f, Bloom - Weapon->SpreadRecovery * DeltaSeconds);
}

void FEvacSpreadState::AddShot(const UEvacWeaponDefinition* Weapon)
{
	if (!IsValid(Weapon))
	{
		return;
	}
	Bloom = FMath::Min(Bloom + Weapon->SpreadPerShot, FMath::Max(0.f, Weapon->MaxSpread - FMath::Max(0.f, Base)));
}

float FEvacSpreadState::GetAngle(const UEvacWeaponDefinition* Weapon) const
{
	if (!IsValid(Weapon))
	{
		return 0.f;
	}
	const float Stance = Base < 0.f ? Weapon->HipSpread : Base;
	return FMath::Min(Stance + Movement + Bloom, FMath::Max(Weapon->MaxSpread, Weapon->HipSpread));
}
