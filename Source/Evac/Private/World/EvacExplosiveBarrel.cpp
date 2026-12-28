#include "World/EvacExplosiveBarrel.h"

#include "Audio/EvacAudioSettings.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacBlastTraces.h"
#include "Combat/EvacGrenadeDefinition.h"
#include "Combat/EvacStrike.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Evac.h"
#include "EvacWorldHelpers.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"
#include "Perception/AISense_Hearing.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Vehicle/EvacVehicle.h"
#include "World/EvacBreakableBlock.h"
#include "World/EvacMissionSubsystem.h"

namespace EvacBarrel
{
	/** A blast older than this, s, reached this machine late, because its player was far away. */
	constexpr double NewsAge = 2.5;

	/** The zone in which a vehicle sets off the barrel: its radius and the height of its center, cm. */
	constexpr float RamRadius = 130.f;
	constexpr float RamHeight = 50.f;

	/** How far above the lid the marker is, cm. */
	constexpr float MarkLift = 35.f;

	/** The blast starts this far above the barrel's center, cm, so that the floor does not shield anyone from it. */
	constexpr float BlastLift = 20.f;

	/** Shortest delay for the timer, s, because 0 would clear it. */
	constexpr float ShortestDelay = 0.01f;

	/** The grenade's sound, but louder and deeper. */
	constexpr float BlastVolume = 1.2f;
	constexpr float BlastPitch = 0.82f;
}

AEvacExplosiveBarrel::AEvacExplosiveBarrel()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	// Nothing is sent until it blows up.
	NetDormancy = DORM_Initial;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));

	RamZone = CreateDefaultSubobject<USphereComponent>(TEXT("RamZone"));
	RamZone->SetupAttachment(Mesh);
	RamZone->InitSphereRadius(EvacBarrel::RamRadius);
	RamZone->SetRelativeLocation(FVector(0.f, 0.f, EvacBarrel::RamHeight));
	RamZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	RamZone->SetCollisionObjectType(ECC_WorldDynamic);
	RamZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	RamZone->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Overlap);
	RamZone->SetCanEverAffectNavigation(false);
}

void AEvacExplosiveBarrel::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvacExplosiveBarrel, bExploded);
	DOREPLIFETIME(AEvacExplosiveBarrel, ExplodedAt);
}

void AEvacExplosiveBarrel::BeginPlay()
{
	Super::BeginPlay();
	if (UEvacMissionSubsystem* Registry = UEvacMissionSubsystem::Get(this))
	{
		Registry->Register(this);
	}
	if (bExploded)
	{
		ApplyExploded(false);
	}
	else if (HasAuthority())
	{
		RamZone->OnComponentBeginOverlap.AddDynamic(this, &AEvacExplosiveBarrel::OnRammed);
	}
}

void AEvacExplosiveBarrel::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ChainTimerHandle);
	if (UEvacMissionSubsystem* Registry = UEvacMissionSubsystem::Get(this))
	{
		Registry->Unregister(this);
	}
	Super::EndPlay(EndPlayReason);
}

FVector AEvacExplosiveBarrel::GetMarkLocation() const
{
	const FBoxSphereBounds& Bounds = Mesh->Bounds;
	return Bounds.Origin + FVector(0.f, 0.f, Bounds.BoxExtent.Z + EvacBarrel::MarkLift);
}

bool AEvacExplosiveBarrel::IsDangerTo(const FVector& Place) const
{
	// Margin for a character at the very edge who moves a little, cm.
	constexpr float Margin = 20.f;
	return !bExploded
		&& IsValid(Blast)
		&& FVector::DistSquared(GetActorLocation(), Place) < FMath::Square(Blast->Radius + Margin);
}

bool AEvacExplosiveBarrel::IsMarkedFrom(const FVector& From) const
{
	return !bExploded && !Roadblock.IsEmpty() && FVector::DistSquared(GetActorLocation(), From) < FMath::Square(MarkDistance);
}

void AEvacExplosiveBarrel::TakeStrike(const float Damage, AActor* By)
{
	if (!HasAuthority() || bExploded || Damage <= 0.f)
	{
		return;
	}
	DamageTaken += Damage;
	StruckBy = By;
	if (DamageTaken >= Strength && !GetWorldTimerManager().IsTimerActive(ChainTimerHandle))
	{
		// Not inside the shot itself, because the blast may bring down whoever fired. Their ability would end in the middle of
		// its own work, which crashes the game.
		ChainTimerHandle = GetWorldTimerManager().SetTimerForNextTick(this, &AEvacExplosiveBarrel::Explode);
	}
}

void AEvacExplosiveBarrel::TakeBullet(const FHitResult& Hit, const FVector& Direction, const FEvacStrike::FBullet& Bullet)
{
	TakeStrike(Bullet.Damage, Bullet.By);
}

void AEvacExplosiveBarrel::TakeBlast(UPrimitiveComponent* Body, const FVector& Center, const float Radius, AActor* By)
{
	// The blast has to reach the barrel itself, because RamZone is wider.
	if (!HasAuthority() || bExploded || Body != Mesh || GetWorldTimerManager().IsTimerActive(ChainTimerHandle))
	{
		return;
	}
	StruckBy = By;
	const float Delay = FMath::Max(ChainDelay, EvacBarrel::ShortestDelay);
	GetWorldTimerManager().SetTimer(ChainTimerHandle, this, &AEvacExplosiveBarrel::Explode, Delay, /*InbLoop=*/false);
}

void AEvacExplosiveBarrel::OnRammed(UPrimitiveComponent* Zone, AActor* Other, UPrimitiveComponent* OtherBody, int32 BodyIndex, bool bSweep,
	const FHitResult& Hit)
{
	const AEvacVehicle* Vehicle = Cast<AEvacVehicle>(Other);
	if (IsValid(Vehicle) && Vehicle->GetVelocity().Size() > RamSpeed)
	{
		// The driver gets the credit for the blast. It hurts no one in a seat.
		TakeStrike(Strength, Vehicle->GetDriver());
	}
}

void AEvacExplosiveBarrel::Explode()
{
	UWorld* World = GetWorld();
	if (!HasAuthority() || bExploded || !IsValid(World))
	{
		return;
	}
	FlushNetDormancy();
	bExploded = true;
	ExplodedAt = UE::Evac::GetServerTime(World);
	const FVector Center = Mesh->Bounds.Origin + FVector(0.f, 0.f, EvacBarrel::BlastLift);
	// Remove the barrel first: the blast looks for walls around it, and the barrel itself must not count as one.
	ApplyExploded(true);

	AActor* Source = StruckBy.IsValid() ? StruckBy.Get() : static_cast<AActor*>(this);
	UE_LOG(LogEvac, Log, TEXT("%s exploded, set off by %s."), *GetName(), *Source->GetName());
	for (AEvacBreakableBlock* Block : Roadblock)
	{
		if (IsValid(Block))
		{
			const FVector BlockAt = Block->GetActorLocation();
			const FVector Way = (BlockAt - GetActorLocation()).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
			Block->TakeStrike(TNumericLimits<float>::Max(), BlockAt, Way);
		}
	}
	if (IsValid(Blast))
	{
		FEvacStrike::HurtAround(World, Center, Blast, Source, this);
		FEvacStrike::Blast(World, Center, Blast->Radius, FEvacStrike::BarrelMomentum, this, Source);
	}
	else
	{
		UE_LOG(LogEvac, Warning, TEXT("%s has no Blast data: it goes off without hurting anyone."), *GetName());
	}
	UAISense_Hearing::ReportNoiseEvent(World, Center, 1.f, Source, 0.f, NAME_None);
	ForceNetUpdate();
}

void AEvacExplosiveBarrel::OnRep_Exploded()
{
	// If this comes before BeginPlay, the barrel blew up before this player came, and BeginPlay removes it.
	if (bExploded && HasActorBegunPlay())
	{
		ApplyExploded(UE::Evac::IsNews(GetWorld(), ExplodedAt, EvacBarrel::NewsAge));
	}
}

void AEvacExplosiveBarrel::ApplyExploded(const bool bSeen)
{
	const FVector Center = Mesh->Bounds.Origin;
	Mesh->SetHiddenInGame(true);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	RamZone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	UE_LOG(LogEvac, Verbose, TEXT("Event: OnExploded %s"), *GetName());
	OnExploded.Broadcast();
	if (!bSeen || !IsValid(Blast) || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (IsValid(Blast->ExplosionSound))
	{
		UEvacAudioSettings::PlayAt(this, Blast->ExplosionSound, Center, EvacBarrel::BlastVolume, EvacBarrel::BlastPitch,
			UEvacAudioSettings::GetLoudAttenuation());
	}
	if (IsValid(Blast->ExplosionEffect))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Blast->ExplosionEffect, Center, FRotator::ZeroRotator,
			FVector(EffectScale));
	}
	FEvacBlastTraces::Leave(GetWorld(), Center, Blast, this);
}
