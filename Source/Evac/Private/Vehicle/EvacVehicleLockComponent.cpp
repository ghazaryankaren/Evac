#include "Vehicle/EvacVehicleLockComponent.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Engine/World.h"
#include "Evac.h"
#include "EvacUIText.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Vehicle/EvacGasCan.h"
#include "Vehicle/EvacVehicle.h"

UEvacVehicleLockComponent::UEvacVehicleLockComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UEvacVehicleLockComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UEvacVehicleLockComponent, bLocked);
	DOREPLIFETIME(UEvacVehicleLockComponent, KeyHolder);
}

void UEvacVehicleLockComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(OpenTimerHandle);
	Super::EndPlay(EndPlayReason);
}

AEvacVehicle* UEvacVehicleLockComponent::GetVehicle() const
{
	return CastChecked<AEvacVehicle>(GetOwner());
}

void UEvacVehicleLockComponent::LockForKeys()
{
	AEvacVehicle* Vehicle = GetVehicle();
	if (!Vehicle->HasAuthority() || bKeysGiven || IsValid(Vehicle->GetDriver()) || IsValid(Vehicle->GetPassenger()))
	{
		return;
	}
	bLocked = true;
	UE_LOG(LogEvac, Log, TEXT("%s: locked, its keys lie about"), *Vehicle->GetName());
	Vehicle->ForceNetUpdate();
	// Nothing reports when the bot takes over from the player who has the keys, so check now and then.
	constexpr float LookSeconds = 0.5f;
	GetWorld()->GetTimerManager().SetTimer(OpenTimerHandle, this, &UEvacVehicleLockComponent::OpenIfNeeded, LookSeconds, /*InbLoop=*/true);
}

void UEvacVehicleLockComponent::GiveKeys(AEvacSurvivorCharacter* Character)
{
	if (!GetOwner()->HasAuthority())
	{
		return;
	}
	KeyHolder = Character;
	bKeysGiven = true;
	UE_LOG(LogEvac, Log, TEXT("%s: its keys go to %s"), *GetOwner()->GetName(), *GetNameSafe(Character));
	GetOwner()->ForceNetUpdate();
}

void UEvacVehicleLockComponent::OpenIfNeeded()
{
	AEvacVehicle* Vehicle = GetVehicle();
	if (!bLocked)
	{
		return;
	}
	// Not only the key holder: tests seat survivors past the doors.
	const bool bSomebodyIn = IsValid(Vehicle->GetDriver()) || IsValid(Vehicle->GetPassenger());
	// The key holder's player has left and the bot took over, or the character is gone. The other player must not be locked out
	// for good.
	const bool bNoPlayerHasThem = bKeysGiven && (!IsValid(KeyHolder) || KeyHolder->IsBot());
	if (bSomebodyIn || bNoPlayerHasThem)
	{
		bLocked = false;
		GetWorld()->GetTimerManager().ClearTimer(OpenTimerHandle);
		UE_LOG(LogEvac, Log, TEXT("%s: open to everybody from now on"), *Vehicle->GetName());
		Vehicle->ForceNetUpdate();
	}
}

bool UEvacVehicleLockComponent::CanPass(const AEvacSurvivorCharacter* Character) const
{
	return CanOpenFor({ .bLocked = bLocked, .bHoldsKeys = IsValid(KeyHolder) && KeyHolder == Character });
}

FText UEvacVehicleLockComponent::GetRefusalText(const AEvacSurvivorCharacter* Character) const
{
	if (!IsValid(Character) || Character->IsBot() || IsValid(Character->GetCarriedGasCan()) || CanPass(Character))
	{
		return FText::GetEmpty();
	}
	const UEvacSurvivorDefinition* Holder = IsValid(KeyHolder) ? KeyHolder->GetSurvivor() : nullptr;
	if (!IsValid(Holder))
	{
		return UE_EVAC_UI_TEXT("Prompt.LockedNoKeys");
	}
	FFormatNamedArguments Arguments;
	Arguments.Add(TEXT("Name"), Holder->DisplayName);
	return FText::Format(UE_EVAC_UI_TEXT("Prompt.LockedOther"), Arguments);
}
