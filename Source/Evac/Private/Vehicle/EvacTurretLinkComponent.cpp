#include "Vehicle/EvacTurretLinkComponent.h"

#include "GameFramework/PlayerController.h"

UEvacTurretLinkComponent::UEvacTurretLinkComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

UEvacTurretLinkComponent* UEvacTurretLinkComponent::Ensure(APlayerController* Player)
{
	if (!IsValid(Player) || !Player->HasAuthority())
	{
		return nullptr;
	}
	if (UEvacTurretLinkComponent* Existing = Player->FindComponentByClass<UEvacTurretLinkComponent>())
	{
		return Existing;
	}
	UEvacTurretLinkComponent* Link = NewObject<UEvacTurretLinkComponent>(Player);
	Link->RegisterComponent();
	return Link;
}

APlayerController* UEvacTurretLinkComponent::GetPlayer() const
{
	return Cast<APlayerController>(GetOwner());
}

void UEvacTurretLinkComponent::ServerAim_Implementation(UEvacTurretComponent* Turret, uint16 Yaw, uint16 Pitch)
{
	if (IsValid(Turret))
	{
		Turret->AcceptAim(GetPlayer(), Yaw, Pitch);
	}
}

void UEvacTurretLinkComponent::ServerShot_Implementation(UEvacTurretComponent* Turret, const FEvacTurretShot& Shot)
{
	if (IsValid(Turret))
	{
		Turret->AcceptShot(GetPlayer(), Shot);
	}
}

void UEvacTurretLinkComponent::ServerCeaseFire_Implementation(UEvacTurretComponent* Turret)
{
	if (IsValid(Turret))
	{
		Turret->AcceptCeaseFire(GetPlayer());
	}
}
