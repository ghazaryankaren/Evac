#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "EvacRideable.generated.h"

class AEvacCharacter;
class AEvacSurvivorCharacter;
class UEvacInteractableComponent;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UEvacRideable : public UInterface
{
	GENERATED_BODY()
};

/** Something that survivors ride in: the vehicle or the helicopter. See AEvacCharacter::GetCurrentVehicle. */
class IEvacRideable
{
	GENERATED_BODY()

public:
	/**
	 * Server only. Lets the rider out, on the side from which they can reach Goal if it is not null. May refuse, for example at
	 * speed or after the lift-off, and then returns false.
	 */
	virtual bool LetOut(AEvacSurvivorCharacter* Rider, const FVector* Goal) = 0;

	/** Returns the door for those who do not drive. It may be shut or lead to a taken seat, see HasSeatFor. */
	virtual UEvacInteractableComponent* GetPassengerDoor() const = 0;

	/** Whether there is a seat for that character behind the passenger door now. */
	virtual bool HasSeatFor(const AEvacCharacter* Rider) const = 0;

	/** Whether the cabin hides the riders completely: nobody sees or hurts them. */
	virtual bool HasClosedCabin() const = 0;
};
