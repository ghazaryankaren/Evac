#include "Camera/EvacPeekTrace.h"

#include "Characters/EvacCharacter.h"
#include "Combat/EvacShotTrace.h"
#include "Components/ActorComponent.h"
#include "Engine/World.h"

namespace UE::Evac::Peek
{
	bool IsBlocked(const UWorld* World, const AEvacCharacter* Who, const FVector& From, const FVector& To)
	{
		if (!IsValid(World) || !IsValid(Who))
		{
			return false;
		}
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		Objects.AddObjectTypesToQuery(ECC_Vehicle);
		Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacPeek), /*bInTraceComplex=*/false, Who);
		FHitResult Hit;
		return FEvacShotTrace::FindStop(World, Hit, From, To, Objects, Params);
	}
}
