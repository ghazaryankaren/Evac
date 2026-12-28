#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SpringArmComponent.h"
#include "EvacCameraBoomComponent.generated.h"

/**
 * The survivor's camera boom. Shortens at once when something is in the way, so the camera never sees through a wall, and grows
 * back gradually. The engine's boom grows back in one frame, which makes the camera jump near thin objects.
 */
UCLASS(ClassGroup = Camera, meta = (BlueprintSpawnableComponent))
class UEvacCameraBoomComponent final : public USpringArmComponent
{
	GENERATED_BODY()

public:
	/**
	 * Returns the boom length for this frame. Held is the length in the previous frame, below 0 for none; Free is how far the
	 * path behind is clear now. Kept apart from the world so that tests can check it.
	 */
	static float GetNextLength(const float Held, const float Free, const float DeltaTime, const float Speed);

protected:
	virtual FVector BlendLocations(const FVector& DesiredArmLocation, const FVector& TraceHitLocation, const bool bHitSomething,
		const float DeltaTime) override;

private:
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Camera", meta = (ClampMin = "0"))
	float ReturnSpeed = 5.f;

	/** The boom length in the previous frame, cm. Below 0 for none. */
	float HeldLength = -1.f;
};
