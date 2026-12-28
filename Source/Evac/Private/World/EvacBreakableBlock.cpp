#include "World/EvacBreakableBlock.h"

#include "Audio/EvacAudioSettings.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Evac.h"
#include "EvacWorldHelpers.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "GeometryCollection/GeometryCollectionObject.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"

namespace EvacBreakableBlock
{
	/** A break older than this, s, reached this machine late, because its player was far away. */
	constexpr double NewsAge = 2.5;

	/**
	 * The pieces are first drawn a frame or two after they are registered, from their positions in the block, so the whole block
	 * is hidden this much later, s.
	 */
	constexpr float PutAwayDelay = 0.04f;

	/** The pitch varies a little, so that two blocks do not sound the same. */
	constexpr float MinPitch = 0.92f;
	constexpr float MaxPitch = 1.08f;

	/** The push outward from the hit point: its radius in block radii and its speed as a share of ThrowSpeed. */
	constexpr float BurstRadii = 2.f;
	constexpr float BurstShare = 0.8f;

	/** Share of the blast radius within which the block breaks. */
	constexpr float BlastShare = 0.5f;
}

AEvacBreakableBlock::AEvacBreakableBlock()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	// Nothing is sent until it breaks.
	NetDormancy = DORM_Initial;

	Whole = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Whole"));
	SetRootComponent(Whole);
	Whole->SetMobility(EComponentMobility::Static);
	Whole->SetCollisionProfileName(TEXT("BlockAll"));
}

void AEvacBreakableBlock::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvacBreakableBlock, Break);
}

void AEvacBreakableBlock::BeginPlay()
{
	Super::BeginPlay();
	if (Break.bBroken)
	{
		ApplyBreak(false);
		return;
	}
	if (!IsValid(Pieces))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s has no Pieces: it will vanish when it breaks."), *GetName());
	}
	MakePieces();
}

void AEvacBreakableBlock::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(PutAwayTimerHandle);
	Super::EndPlay(EndPlayReason);
}

void AEvacBreakableBlock::MakePieces()
{
	if (!IsValid(Pieces) || IsValid(Flying) || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// Created at the start but registered only when the block breaks, so that the shaders are requested early. If they were
	// requested at the break, they would be ready some frames late, and the block would disappear before its pieces are visible.
	Flying = NewObject<UGeometryCollectionComponent>(this, TEXT("Flying"));
	Flying->SetMobility(EComponentMobility::Movable);
	Flying->SetRestCollection(Pieces);
	Flying->SetCollisionProfileName(TEXT("PhysicsActor"));
	for (const ECollisionChannel Channel : { ECC_Pawn, ECC_Vehicle, ECC_Camera, ECC_Visibility, ECC_PhysicsBody })
	{
		Flying->SetCollisionResponseToChannel(Channel, ECR_Ignore);
	}
	Flying->SetCanEverAffectNavigation(false);
	Flying->PrecachePSOs();
}

void AEvacBreakableBlock::TakeStrike(const float Damage, const FVector& Point, const FVector& Way)
{
	if (!HasAuthority() || Break.bBroken || Damage <= 0.f)
	{
		return;
	}
	DamageTaken = FMath::Min(DamageTaken + Damage, Strength);
	if (DamageTaken < Strength)
	{
		return;
	}
	FlushNetDormancy();
	Break.bBroken = true;
	Break.Point = Point;
	Break.Way = Way.GetSafeNormal();
	Break.At = UE::Evac::GetServerTime(GetWorld());
	UE_LOG(LogEvac, Log, TEXT("%s broke after %.0f damage."), *GetName(), DamageTaken);
	ApplyBreak(true);
	ForceNetUpdate();
}

void AEvacBreakableBlock::TakeBullet(const FHitResult& Hit, const FVector& Direction, const FEvacStrike::FBullet& Bullet)
{
	TakeStrike(Bullet.BlockDamage, Hit.ImpactPoint, Direction);
}

void AEvacBreakableBlock::TakeBlast(UPrimitiveComponent* Body, const FVector& Center, const float Radius, AActor* By)
{
	if (!IsValid(Body))
	{
		return;
	}
	const FVector Middle = Body->Bounds.Origin;
	FVector Nearest = Middle;
	const float Distance = Body->GetClosestPointOnCollision(Center, Nearest);
	if (Distance >= 0.f && Distance <= Radius * EvacBreakableBlock::BlastShare)
	{
		TakeStrike(TNumericLimits<float>::Max(), Nearest, (Middle - Center).GetSafeNormal());
	}
}

void AEvacBreakableBlock::OnRep_Break()
{
	// If this comes before BeginPlay, the block broke before this player came, and BeginPlay removes it.
	if (Break.bBroken && HasActorBegunPlay())
	{
		ApplyBreak(UE::Evac::IsNews(GetWorld(), Break.At, EvacBreakableBlock::NewsAge));
	}
}

void AEvacBreakableBlock::ApplyBreak(const bool bSeen)
{
	Whole->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const bool bAlreadyFlying = IsValid(Flying) && Flying->IsRegistered();
	if (!bSeen || bAlreadyFlying || GetNetMode() == NM_DedicatedServer)
	{
		Whole->SetHiddenInGame(true);
		return;
	}
	const FTimerDelegate PutAwayDelegate = FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		Whole->SetHiddenInGame(true);
	});
	GetWorldTimerManager().SetTimer(PutAwayTimerHandle, PutAwayDelegate, EvacBreakableBlock::PutAwayDelay, /*InbLoop=*/false);
	if (IsValid(BreakEffect))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, BreakEffect, Whole->Bounds.Origin, FRotator::ZeroRotator,
			FVector(BreakEffectScale));
	}
	const float Pitch = FMath::FRandRange(EvacBreakableBlock::MinPitch, EvacBreakableBlock::MaxPitch);
	UEvacAudioSettings::PlayAt(this, BreakSound, Whole->Bounds.Origin, /*Volume=*/1.f, Pitch, UEvacAudioSettings::GetLoudAttenuation());
	MakePieces();
	if (!IsValid(Flying))
	{
		return;
	}
	Flying->SetWorldTransform(Whole->GetComponentTransform());
	Flying->RegisterComponent();
	Flying->SetSimulatePhysics(true);
	// All the joints break at once. Then the hit throws the pieces along its direction and away from where it landed.
	Flying->CrumbleActiveClusters();
	const FVector Throw = FVector(Break.Way) * ThrowSpeed;
	Flying->AddImpulse(Throw, NAME_None, /*bVelChange=*/true);
	Flying->AddRadialImpulse(Break.Point, Whole->Bounds.SphereRadius * EvacBreakableBlock::BurstRadii,
		ThrowSpeed * EvacBreakableBlock::BurstShare, ERadialImpulseFalloff::RIF_Linear, /*bVelChange=*/true);
}
