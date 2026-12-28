#include "Combat/EvacStrike.h"

#include "Characters/EvacCharacter.h"
#include "Combat/EvacDamageLibrary.h"
#include "Combat/EvacGrenadeDefinition.h"
#include "Combat/EvacShotTrace.h"
#include "Combat/EvacStrikeTarget.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"

namespace EvacBlast
{
	/** The knock pushes away from the center, plus this share of it upward. */
	constexpr float UpShare = 0.5f;

	/** The knock is applied this far in front of the object's center, so that it spins as it flies. */
	constexpr float KnockDepth = 10.f;
}

float FEvacStrike::GetKnockSpeed(const float Momentum, const float Mass)
{
	return Mass > 0.f ? FMath::Min(Momentum / Mass, FastestKnock) : 0.f;
}

void FEvacStrike::Strike(const FHitResult& Hit, const FVector& Direction, const FBullet& Bullet)
{
	if (IEvacStrikeTarget* Target = Cast<IEvacStrikeTarget>(Hit.GetActor()))
	{
		Target->TakeBullet(Hit, Direction, Bullet);
		return;
	}
	UPrimitiveComponent* Body = Hit.GetComponent();
	if (IsValid(Body) && !IsValid(Cast<AEvacCharacter>(Hit.GetActor())) && Body->IsSimulatingPhysics())
	{
		const float Speed = GetKnockSpeed(Bullet.Momentum, Body->GetMass());
		Body->AddVelocityChangeImpulseAtLocation(Direction.GetSafeNormal() * Speed, Hit.ImpactPoint);
	}
}

void FEvacStrike::Blast(UWorld* World, const FVector& Center, const float Radius, const float Momentum, AActor* Ignored, AActor* By)
{
	if (!IsValid(World))
	{
		return;
	}
	FCollisionObjectQueryParams Objects(ECC_PhysicsBody);
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	TArray<FOverlapResult> Overlaps;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacBlastThings), /*bInTraceComplex=*/false, Ignored);
	World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, Objects, FCollisionShape::MakeSphere(Radius), Params);
	TSet<const UPrimitiveComponent*> Done;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		UPrimitiveComponent* Body = Overlap.GetComponent();
		if (!IsValid(Body) || Done.Contains(Body) || IsValid(Cast<AEvacCharacter>(Overlap.GetActor())))
		{
			continue;
		}
		Done.Add(Body);
		if (IEvacStrikeTarget* Target = Cast<IEvacStrikeTarget>(Overlap.GetActor()))
		{
			Target->TakeBlast(Body, Center, Radius, By);
		}
		else if (Body->IsSimulatingPhysics())
		{
			const FVector Middle = Body->Bounds.Origin;
			const FVector Away = (Middle - Center).GetSafeNormal();
			const float Share = 1.f - FMath::Clamp(static_cast<float>(FVector::Dist(Center, Middle)) / Radius, 0.f, 1.f);
			const FVector Way = (Away + FVector(0.f, 0.f, EvacBlast::UpShare)).GetSafeNormal();
			const float Speed = GetKnockSpeed(Momentum, Body->GetMass());
			Body->AddVelocityChangeImpulseAtLocation(Way * Speed * Share, Middle - Away * EvacBlast::KnockDepth);
		}
	}
}

void FEvacStrike::HurtAround(UWorld* World, const FVector& Center, const UEvacGrenadeDefinition* Data, AActor* Source,
	const AActor* Ignored)
{
	if (!IsValid(World) || !IsValid(Data) || !IsValid(Source))
	{
		return;
	}
	TArray<FOverlapResult> Overlaps;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacBlastPeople), /*bInTraceComplex=*/false, Ignored);
	World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(Data->Radius), Params);

	TSet<AEvacCharacter*> Hurt;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AEvacCharacter* Target = Cast<AEvacCharacter>(Overlap.GetActor());
		if (!IsValid(Target) || Target->IsDead() || Hurt.Contains(Target))
		{
			continue;
		}
		Hurt.Add(Target);
		if (FEvacShotTrace::IsHidden(Target, Center, Ignored))
		{
			continue;
		}
		const FVector TargetCenter = Target->GetActorLocation();
		const float Damage = Data->GetDamageAt(FVector::Dist(Center, TargetCenter));
		if (Damage <= 0.f)
		{
			continue;
		}
		// Start the trace at the blast: the target's hit reaction takes its direction from the trace start.
		FHitResult Hit(Target, nullptr, TargetCenter, (TargetCenter - Center).GetSafeNormal());
		Hit.TraceStart = Center;
		Hit.TraceEnd = TargetCenter;
		UEvacDamageLibrary::ApplyDamage(Source, Target, Damage, Hit, Data->OwnSideShare);
	}
}
