#pragma once

#include "CoreMinimal.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TimerHandle.h"
#include "EvacBlastPiece.generated.h"

class UInstancedStaticMeshComponent;

/**
 * A light object thrown into the air by a blast: an instance taken out of its scenery batch. Cosmetic: every machine spawns its
 * own, and it does not collide with characters.
 */
UCLASS(NotPlaceable, Transient)
class AEvacBlastPiece final : public AStaticMeshActor
{
	GENERATED_BODY()

public:
	/**
	 * Copies the look of the instance and flies away from the blast, faster near its center. Center is in world space, Reach is
	 * above 0.
	 */
	void Throw(const UInstancedStaticMeshComponent* From, const FVector& Center, const float Reach);

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void ComeToRest();

	FTimerHandle RestTimerHandle;
};
