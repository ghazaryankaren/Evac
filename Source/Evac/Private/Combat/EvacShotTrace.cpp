#include "Combat/EvacShotTrace.h"

#include "Characters/EvacCharacter.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Vehicle/EvacVehicle.h"

FCollisionObjectQueryParams FEvacShotTrace::GetShotObjects()
{
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	// Vehicle bodies: a shot at someone inside hits the cab.
	Objects.AddObjectTypesToQuery(ECC_Vehicle);
	// Loose objects: crates, barrels, cones.
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	return Objects;
}

bool FEvacShotTrace::CanStopShot(const FHitResult& Hit)
{
	if (const AEvacCharacter* Body = Cast<AEvacCharacter>(Hit.GetActor()))
	{
		// A body on the ground, whether a downed survivor or a dead enemy, keeps its standing capsule, so let the shot pass
		// through it.
		return !Body->IsDead();
	}
	if (IsValid(Cast<AEvacVehicle>(Hit.GetActor())))
	{
		return true;
	}
	const UPrimitiveComponent* Component = Hit.GetComponent();
	return !IsValid(Component) || Component->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Block;
}

bool FEvacShotTrace::FindStop(const UWorld* InWorld, FHitResult& OutHit, const FVector& InStart, const FVector& InEnd,
	const FCollisionObjectQueryParams& InObjects, const FCollisionQueryParams& InParams)
{
	if (!IsValid(InWorld))
	{
		return false;
	}
	FCollisionQueryParams Passing = InParams;
	// Each pass ignores one more object. The limit only guards against a line through a whole pile of them.
	constexpr int32 MaxPasses = 32;
	for (int32 Pass = 0; Pass < MaxPasses; ++Pass)
	{
		if (!InWorld->LineTraceSingleByObjectType(OutHit, InStart, InEnd, InObjects, Passing))
		{
			return false;
		}
		if (CanStopShot(OutHit))
		{
			return true;
		}
		if (AEvacCharacter* Body = Cast<AEvacCharacter>(OutHit.GetActor()))
		{
			Passing.AddIgnoredActor(Body);
		}
		else
		{
			Passing.AddIgnoredComponent(OutHit.GetComponent());
		}
	}
	OutHit = FHitResult();
	return false;
}

bool FEvacShotTrace::IsCovered(const UWorld* InWorld, const FVector& InFrom, const FVector& InTo, const FCollisionQueryParams& InParams)
{
	// Door leaves are WorldDynamic, and so are the weapons, ammo and gas cans on the floor. Objects that characters can walk through hide
	// nobody.
	FCollisionObjectQueryParams Cover(ECC_WorldStatic);
	Cover.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Passing = InParams;
	// Only a safeguard against a line through a whole pile of such objects.
	constexpr int32 MaxPasses = 8;
	for (int32 Pass = 0; Pass < MaxPasses; ++Pass)
	{
		FHitResult Stop;
		if (!FindStop(InWorld, Stop, InFrom, InTo, Cover, Passing))
		{
			return false;
		}
		const UPrimitiveComponent* Thing = Stop.GetComponent();
		if (!IsValid(Thing) || Thing->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block)
		{
			return true;
		}
		Passing.AddIgnoredComponent(Thing);
	}
	return false;
}

bool FEvacShotTrace::IsHidden(const AEvacCharacter* Target, const FVector& From, const AActor* Ignored)
{
	if (!IsValid(Target))
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacCover), /*bInTraceComplex=*/false, Ignored);
	Params.AddIgnoredActor(Target);
	Params.AddIgnoredActor(Target->GetCurrentVehicle());
	return IsCovered(Target->GetWorld(), From, Target->GetActorLocation(), Params)
		&& IsCovered(Target->GetWorld(), From, Target->GetPawnViewLocation(), Params);
}

bool FEvacShotTrace::IsCoveredFromBlow(const AEvacCharacter* Attacker, const AEvacCharacter* Target)
{
	return IsValid(Attacker) && IsHidden(Target, Attacker->GetPawnViewLocation(), Attacker);
}
