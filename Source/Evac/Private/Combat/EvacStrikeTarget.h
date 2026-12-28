#pragma once

#include "CoreMinimal.h"
#include "Combat/EvacStrike.h"
#include "UObject/Interface.h"
#include "EvacStrikeTarget.generated.h"

class AActor;
class UPrimitiveComponent;
struct FHitResult;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UEvacStrikeTarget : public UInterface
{
	GENERATED_BODY()
};

/** An object that reacts to bullets and blasts in its own way, see FEvacStrike. All other objects are only pushed. */
class IEvacStrikeTarget
{
	GENERATED_BODY()

public:
	/** Server only. Direction may have any length. */
	virtual void TakeBullet(const FHitResult& Hit, const FVector& Direction, const FEvacStrike::FBullet& Bullet) = 0;

	/**
	 * Server only. Called once for each component of the object within the radius of the blast.
	 *
	 * @param Body The component that the blast has reached.
	 * @param Radius Radius of the whole blast, cm.
	 * @param By Whoever gets the credit for the blast.
	 */
	virtual void TakeBlast(UPrimitiveComponent* Body, const FVector& Center, const float Radius, AActor* By) = 0;
};
