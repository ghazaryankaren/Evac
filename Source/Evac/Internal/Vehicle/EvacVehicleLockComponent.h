#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "EvacVehicleLockComponent.generated.h"

class AEvacSurvivorCharacter;
class AEvacVehicle;

/** Keeps the vehicle's doors locked until the survivor who found the keys gets in. */
UCLASS(ClassGroup = (Evac))
class UEvacVehicleLockComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	/** What CanOpenFor needs to know about the vehicle and about the character who wants to get in. */
	struct FState
	{
		bool bLocked = false;
		bool bHoldsKeys = false;
	};

	UEvacVehicleLockComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server only. Does nothing once the keys have been found. */
	void LockForKeys();

	/** Server only. */
	void GiveKeys(AEvacSurvivorCharacter* Character);

	/** Server only. Unlocks the doors for good if there is a reason to. Called when a survivor gets in. */
	void OpenIfNeeded();

	bool IsLocked() const
	{
		return bLocked;
	}

	/** Null until the keys are found. */
	AEvacSurvivorCharacter* GetKeyHolder() const
	{
		return KeyHolder;
	}

	bool CanPass(const AEvacSurvivorCharacter* Character) const;

	/** Says where the keys are or who has them. Empty when the door opens. */
	FText GetRefusalText(const AEvacSurvivorCharacter* Character) const;

	static bool CanOpenFor(const FState& State)
	{
		return !State.bLocked || State.bHoldsKeys;
	}

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Never null: only a vehicle has this component. */
	AEvacVehicle* GetVehicle() const;

	UPROPERTY(Transient, Replicated)
	bool bLocked = false;

	UPROPERTY(Transient, Replicated)
	TObjectPtr<AEvacSurvivorCharacter> KeyHolder;

	/** Server only. The keys have already been found, so the vehicle never locks again. */
	bool bKeysGiven = false;

	/** Server only. Runs while the vehicle is locked. */
	FTimerHandle OpenTimerHandle;
};
