#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "EvacRamBarrier.generated.h"

class UBoxComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * A fence that a vehicle can break through at speed. The panels fall under each machine's own physics and collide with no one, so
 * they may land differently on each machine.
 */
UCLASS()
class AEvacRamBarrier final : public AActor
{
	GENERATED_BODY()

public:
	AEvacRamBarrier();

	UFUNCTION(BlueprintPure, Category = "Evac|Ram")
	bool IsBroken() const
	{
		return bBroken;
	}

	/**
	 * Whether the vehicle is fast enough and drives into the fence rather than along it. Requiring the full speed across the
	 * fence would be too strict for a vehicle that comes in at an angle. SpeedAcrossKmh is the part of SpeedKmh across the fence,
	 * in either direction.
	 */
	static bool ShouldBreakAt(const float SpeedKmh, const float SpeedAcrossKmh, const float BreakSpeedKmh)
	{
		// With less than this share of the break speed going across, the vehicle is driving along the fence.
		constexpr float LeastShareAcross = 0.3f;
		return SpeedKmh >= BreakSpeedKmh && FMath::Abs(SpeedAcrossKmh) >= LeastShareAcross * BreakSpeedKmh;
	}

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(const float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_Broken();

	/** Also runs in the editor. Fits the box around the panels as well. */
	void BuildPanels();

	/** Server only, once. Direction is where the vehicle is heading, any length. */
	void Break(const FVector& Direction);

	/** Later calls do nothing. */
	void ApplyBroken();

	/** Every machine. Throws a panel away from the vehicle. Index picks which way it spins. */
	void ThrowPanel(UStaticMeshComponent* Panel, const int32 Index) const;

	/** Every machine. Lays a panel flat on the spot, away from the vehicle. */
	void LayPanel(UStaticMeshComponent* Panel) const;

	void FreezePanels();

	/** Fitted around the panels. Also blocks navigation until the fence is broken. */
	UPROPERTY(VisibleAnywhere, Category = "Evac|Ram")
	TObjectPtr<UBoxComponent> Blocker;

	UPROPERTY(EditAnywhere, Category = "Evac|Ram")
	TObjectPtr<UStaticMesh> PanelMesh;

	UPROPERTY(EditAnywhere, Category = "Evac|Ram", meta = (ClampMin = "1"))
	int32 PanelCount = 2;

	/** In the actor's space. */
	UPROPERTY(EditAnywhere, Category = "Evac|Ram")
	FVector PanelStep = FVector(0.f, 400.f, 0.f);

	/** Of the first panel, in the actor's space. */
	UPROPERTY(EditAnywhere, Category = "Evac|Ram")
	FTransform PanelOffset;

	UPROPERTY(EditAnywhere, Category = "Evac|Ram", meta = (ClampMin = "0", Units = "km/h"))
	float BreakSpeed = 15.f;

	/** In front of and behind the fence. */
	UPROPERTY(EditAnywhere, Category = "Evac|Ram", meta = (ClampMin = "0", Units = "cm"))
	float SensorDepth = 150.f;

	UPROPERTY(EditAnywhere, Category = "Evac|Ram", meta = (ClampMin = "0"))
	float PanelLaunchSpeed = 700.f;

	/** Sent to the objectives when the fence breaks. */
	UPROPERTY(EditAnywhere, Category = "Evac|Ram", meta = (Categories = "Objective"))
	FGameplayTag BrokenEvent;

	UPROPERTY(ReplicatedUsing = OnRep_Broken)
	bool bBroken = false;

	UPROPERTY(Replicated)
	FVector_NetQuantizeNormal BreakDirection = FVector::ForwardVector;

	/** Server time, s. */
	UPROPERTY(Replicated)
	double BrokenAt = 0.0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Panels;

	bool bAppliedBroken = false;
	FTimerHandle FreezeTimerHandle;
};
