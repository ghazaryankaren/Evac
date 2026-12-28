#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EvacThrowPreviewComponent.generated.h"

class AActor;
class UDecalComponent;
class UEvacGrenadeDefinition;
class USplineMeshComponent;
class UWorld;

/**
 * Predicts the flight of a grenade before it is thrown, using the same steps and bounces as its projectile movement. Kept apart
 * from the component that draws it, so that the flight can be tested on its own.
 */
struct FEvacThrowPath
{
	/**
	 * Returns where a grenade leaves the hand for this aim, closer to the body when a wall or a door is in the way. The preview and the
	 * throw both use it, so they match. Returns the thrower's location for a null grenade.
	 */
	static FVector GetStart(const AActor* Thrower, const UEvacGrenadeDefinition* Grenade, const FRotator& Aim);

	/** Grenade provides the fuse time; the path is empty without it. The grenade flies through Thrower. */
	static FEvacThrowPath Predict(const UWorld* World, const FVector& Start, const FVector& Velocity, const UEvacGrenadeDefinition* Grenade,
		const AActor* Thrower);

	/**
	 * Returns the velocity after a bounce, calculated like UProjectileMovementComponent does. Normal is a unit vector; Bounciness
	 * and Friction are as in UEvacGrenadeDefinition.
	 */
	static FVector Bounce(const FVector& Velocity, const FVector& Normal, const float Bounciness, const float Friction);

	/** OutWay is the unit direction of the path at that point. Returns false past the end of the path. */
	static bool TryGetPointAt(const TConstArrayView<FVector> InPath, const double InDistance, FVector& OutPoint, FVector& OutWay);

	static double GetLength(const TConstArrayView<FVector> Path);

	/** Evenly spaced in time, from the hand to where the fuse runs out. */
	TArray<FVector> Points;

	/** Index of the first point where the grenade touches something, or the last point if it touches nothing. */
	int32 FirstTouch = INDEX_NONE;

	/** Where the grenade explodes. */
	FVector End = FVector::ZeroVector;
};

/** Shows the predicted flight of a grenade before it is thrown, only to this machine's player. */
UCLASS()
class UEvacThrowPreviewComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvacThrowPreviewComponent();

	/** Call every frame while the button is held. */
	void Show(const UEvacGrenadeDefinition* Grenade, const FVector& Start, const FVector& Velocity);

	void Hide();

	virtual void OnComponentDestroyed(const bool bDestroyingHierarchy) override;

private:
	/** Creates the dash if there is none yet. Null without a grenade. */
	USplineMeshComponent* GetDash(const int32 Index, const UEvacGrenadeDefinition* Grenade);

	/** Also hides unused dashes. The dashes move toward the end of the path. */
	void ShowDashes(const UEvacGrenadeDefinition* Grenade, const FEvacThrowPath& Path);

	void ShowRing(const UEvacGrenadeDefinition* Grenade, const FVector& Place);

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> Dashes;

	UPROPERTY(Transient)
	TObjectPtr<UDecalComponent> Ring;

	bool bShown = false;
};
