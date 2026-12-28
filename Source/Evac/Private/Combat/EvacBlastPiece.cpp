#include "Combat/EvacBlastPiece.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "TimerManager.h"

namespace EvacBlastPiece
{
	/** Range of the horizontal speed at the center of the blast, cm/s. */
	constexpr float SlowestAside = 350.f;
	constexpr float FastestAside = 700.f;

	/** Range of the upward speed at the center of the blast, cm/s. */
	constexpr float SlowestUp = 350.f;
	constexpr float FastestUp = 650.f;

	/** Spin at the center of the blast, degrees per second. */
	constexpr float Spin = 500.f;

	/** Largest share of the speed lost to distance. */
	constexpr float MostFalloff = 0.85f;

	/** Time in the air and on the ground before the physics is turned off, s. */
	constexpr float RestDelay = 5.f;
}

void AEvacBlastPiece::Throw(const UInstancedStaticMeshComponent* From, const FVector& Center, const float Reach)
{
	if (!IsValid(From))
	{
		return;
	}
	UStaticMeshComponent* Body = GetStaticMeshComponent();
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetStaticMesh(From->GetStaticMesh());
	for (int32 Slot = 0; Slot < From->GetNumMaterials(); ++Slot)
	{
		Body->SetMaterial(Slot, From->GetMaterial(Slot));
	}
	Body->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	for (const ECollisionChannel Channel : { ECC_Pawn, ECC_Vehicle, ECC_PhysicsBody, ECC_WorldDynamic, ECC_Camera, ECC_Visibility })
	{
		Body->SetCollisionResponseToChannel(Channel, ECR_Ignore);
	}
	Body->SetCanEverAffectNavigation(false);
	Body->SetSimulatePhysics(true);

	const FVector Place = GetActorLocation();
	const FVector Away = (Place - Center).GetSafeNormal2D();
	const float Falloff = FMath::Clamp(static_cast<float>(FVector::Dist(Place, Center)) / Reach, 0.f, EvacBlastPiece::MostFalloff);
	const float Share = 1.f - Falloff;
	const FVector Velocity = Away * FMath::FRandRange(EvacBlastPiece::SlowestAside, EvacBlastPiece::FastestAside)
		+ FVector(0.f, 0.f, FMath::FRandRange(EvacBlastPiece::SlowestUp, EvacBlastPiece::FastestUp));
	Body->SetPhysicsLinearVelocity(Velocity * Share);
	Body->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * EvacBlastPiece::Spin * Share);
	GetWorldTimerManager().SetTimer(RestTimerHandle, this, &AEvacBlastPiece::ComeToRest, EvacBlastPiece::RestDelay, /*InbLoop=*/false);
}

void AEvacBlastPiece::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(RestTimerHandle);
	Super::EndPlay(EndPlayReason);
}

void AEvacBlastPiece::ComeToRest()
{
	UStaticMeshComponent* Body = GetStaticMeshComponent();
	Body->SetSimulatePhysics(false);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
