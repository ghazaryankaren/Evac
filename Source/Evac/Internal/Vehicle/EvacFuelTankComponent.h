#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvacFuelTankComponent.generated.h"

class AEvacGasCan;
class AEvacSurvivorCharacter;
class AEvacVehicle;
class UEvacInteractableComponent;
class UEvacInteractionDefinition;

/** Holds the vehicle's fuel. Filled from a gas can at the fuel cap. */
UCLASS(ClassGroup = (Evac))
class UEvacFuelTankComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnFuelChangedDelegate, const bool /*bHasFuel*/);

	UEvacFuelTankComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	bool IsFueled() const
	{
		return FuelBits > 0;
	}

	/** Fuel as shown on this machine, 0 to 1. It rises during a pour. */
	EVAC_API float GetShare() const;

	/** Server only. */
	EVAC_API void SetFueled(const bool bNewFueled);

	/** Server only. Driving uses fuel only while the engine is running. */
	void SetSpending(const bool bNewSpending);

	/** Runs on every machine. From now on the fuel from this can flows into the tank. */
	void NotePouring(const AEvacGasCan* GasCan);

	bool IsCap(const UEvacInteractableComponent* Point) const;

	const UEvacInteractionDefinition* GetCapDefinition() const;

	/**
	 * Returns the fuel left, 0 to 1 like FuelBefore. FullTank is how far a full tank takes the vehicle, m. 0: driving uses no
	 * fuel.
	 */
	static float GetFuelAfter(const float FuelBefore, const float WayCm, const float FullTank);

	/** Broadcast on the server when the tank is filled or runs dry. */
	FOnFuelChangedDelegate OnFuelChanged;

protected:
	virtual void BeginPlay() override;

private:
	/** Never null: only a vehicle has this component. */
	AEvacVehicle* GetVehicle() const;

	/** Server only; 0 to 1. */
	void SetFuel(const float NewFuel);

	/** Checks the floor on the character's side of the vehicle, not under their feet, because they may still be on their way. */
	bool IsCapTooHighForAnimation(const AEvacSurvivorCharacter* Character) const;

	UFUNCTION()
	void OnCapStarted(AEvacSurvivorCharacter* Character);

	UFUNCTION()
	void OnCapCanceled(AEvacSurvivorCharacter* Character);

	UFUNCTION()
	void OnCapCompleted(AEvacSurvivorCharacter* Character);

	UPROPERTY(EditAnywhere, Category = "Evac|Fuel")
	bool bFueledAtStart = false;

	/** Server only; 0 to 1. */
	float Fuel = 0.f;

	/** Fuel as every machine sees it, 0 to 255, rounded up so that only a dry tank is 0. */
	UPROPERTY(Transient, Replicated)
	uint8 FuelBits = 0;

	/** The can that this machine shows pouring into the tank, or the last one that did. */
	TWeakObjectPtr<const AEvacGasCan> PouringCan;

	/** Server only. */
	TWeakObjectPtr<AEvacGasCan> FilledFrom;
};
