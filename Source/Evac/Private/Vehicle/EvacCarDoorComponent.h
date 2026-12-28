#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "EvacCarDoorComponent.generated.h"

class AEvacSurvivorCharacter;

UENUM(BlueprintType)
enum class EEvacCarDoorSeat : uint8
{
	Driver,
	Passenger
};

/** The swing of a car door as plain math, kept apart from the component. */
struct FEvacCarDoorSwing
{
	/** Returns how far the door is open Seconds after the swing began, 0 shut to 1 open. Shut before and after the swing. */
	static float GetOpenAmount(const float Seconds, const float OpenSeconds, const float HoldSeconds, const float CloseSeconds);
};

/**
 * Swings open and shut whenever the occupant of its seat changes. The mesh needs its pivot on the hinge line. Nothing is
 * replicated, because every machine knows who sits where.
 */
UCLASS(ClassGroup = (Evac), meta = (BlueprintSpawnableComponent))
class UEvacCarDoorComponent final : public UStaticMeshComponent
{
	GENERATED_BODY()

public:
	UEvacCarDoorComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	AEvacSurvivorCharacter* GetSitter() const;

	UPROPERTY(EditAnywhere, Category = "Evac|Door")
	EEvacCarDoorSeat Seat = EEvacCarDoorSeat::Driver;

	/**
	 * Around the door's own up axis. The sign sets the direction: a door that extends back from its hinge opens outward with plus
	 * on the left of the vehicle (-Y) and with minus on the right (+Y).
	 */
	UPROPERTY(EditAnywhere, Category = "Evac|Door", meta = (Units = "deg"))
	float OpenAngle = 65.f;

	UPROPERTY(EditAnywhere, Category = "Evac|Door", meta = (ClampMin = "0.05", Units = "s"))
	float OpenSeconds = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Evac|Door", meta = (ClampMin = "0", Units = "s"))
	float HoldSeconds = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Evac|Door", meta = (ClampMin = "0.05", Units = "s"))
	float CloseSeconds = 0.45f;

	TWeakObjectPtr<AEvacSurvivorCharacter> LastSitter;

	/** Rotation of the shut door relative to the body, as set in the Blueprint. */
	FQuat Rest = FQuat::Identity;

	/** World time on this machine, s. Below 0 while the door is shut. */
	double SwingStart = -1.0;
};
