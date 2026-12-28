#include "Combat/EvacGrenade.h"

#include "Audio/EvacAudioSettings.h"
#include "Combat/EvacBlastTraces.h"
#include "Combat/EvacGrenadeDefinition.h"
#include "Combat/EvacStrike.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Evac.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Perception/AISense_Hearing.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

AEvacGrenade::AEvacGrenade()
{
	bReplicates = true;
	SetReplicatingMovement(true);

	// Bounces off the world but flies through characters. Otherwise a grenade that hit the thrower's own capsule, or a teammate
	// right in front, would explode at their feet.
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(UEvacGrenadeDefinition::CollisionRadius);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	RootComponent = Collision;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->UpdatedComponent = Collision;
	Movement->bShouldBounce = true;
	Movement->OnProjectileBounce.AddDynamic(this, &AEvacGrenade::OnBounce);
	Movement->Bounciness = UEvacGrenadeDefinition::Bounciness;
	Movement->Friction = UEvacGrenadeDefinition::Friction;
	Movement->bRotationFollowsVelocity = false;
	// Launch sets the velocity in world space. By default the component treats a velocity set before the spawn as local and
	// rotates it once more by the grenade's rotation, which is the aim.
	Movement->bInitialVelocityInLocalSpace = false;
	Movement->InitialSpeed = 0.f;
	Movement->MaxSpeed = 0.f;
}

void AEvacGrenade::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvacGrenade, Definition);
}

void AEvacGrenade::PostNetReceiveVelocity(const FVector& NewVelocity)
{
	Super::PostNetReceiveVelocity(NewVelocity);
	// The engine does not pass it to the movement component, which flies the client's copy between two updates.
	Movement->Velocity = NewVelocity;
}

void AEvacGrenade::Launch(const UEvacGrenadeDefinition* InDefinition, const FVector& Velocity)
{
	Definition = InDefinition;
	Movement->Velocity = Velocity;
	ApplyDefinition();
}

void AEvacGrenade::BeginPlay()
{
	Super::BeginPlay();
	ApplyDefinition();
	if (!HasAuthority())
	{
		return;
	}
	if (!IsValid(Definition))
	{
		UE_LOG(LogEvac, Error, TEXT("%s: no grenade definition, it will never go off"), *GetName());
		return;
	}
	// Minimum fuse, s: a timer with a delay of 0 would not run.
	constexpr float ShortestFuse = 0.1f;
	const float Delay = FMath::Max(ShortestFuse, Definition->Fuse);
	GetWorldTimerManager().SetTimer(FuseTimerHandle, this, &AEvacGrenade::Explode, Delay, /*InbLoop=*/false);
}

void AEvacGrenade::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(FuseTimerHandle);
	Super::EndPlay(EndPlayReason);
}

void AEvacGrenade::OnBounce(const FHitResult& Hit, const FVector& ImpactVelocity)
{
	if (!IsValid(Definition))
	{
		return;
	}
	FEvacBounceSound::FTuning Tuning;
	Tuning.LoudestSpeed = 1200.f;
	Tuning.LoudestVolume = 1.f;
	Tuning.LowestPitch = 0.95f;
	Tuning.HighestPitch = 1.05f;
	BounceSound.Play(this, Definition->BounceSounds, Hit.ImpactPoint, ImpactVelocity, Tuning);
}

void AEvacGrenade::OnRep_Definition()
{
	ApplyDefinition();
}

void AEvacGrenade::ApplyDefinition()
{
	if (IsValid(Definition) && IsValid(Definition->Mesh))
	{
		Mesh->SetStaticMesh(Definition->Mesh);
	}
}

void AEvacGrenade::Explode()
{
	UWorld* World = GetWorld();
	if (bExploded || !IsValid(World) || !IsValid(Definition))
	{
		return;
	}
	bExploded = true;
	// Height of the blast center above the grenade, so that the ground it lies on does not shield anyone, cm.
	constexpr float BlastHeight = 20.f;
	const FVector Center = GetActorLocation() + FVector(0.f, 0.f, BlastHeight);

	// The thrower is the source: their team decides who takes reduced damage. Without a thrower, it is the grenade itself.
	AActor* Source = GetInstigator();
	if (!IsValid(Source))
	{
		Source = this;
	}
	UE_LOG(LogEvac, Log, TEXT("%s: the grenade of %s goes off at %s"), *GetName(), *Source->GetName(), *Center.ToCompactString());
	FEvacStrike::HurtAround(World, Center, Definition, Source, this);
	FEvacStrike::Blast(World, Center, Definition->Radius, FEvacStrike::GrenadeMomentum, this, Source);

	UAISense_Hearing::ReportNoiseEvent(World, Center, /*Loudness=*/1.f, Source, /*MaxRange=*/0.f, NAME_None);
	MulticastExploded(Center);
	// The actor lives this many seconds longer, so the blast reaches every machine first.
	constexpr float TimeToReplicate = 1.f;
	SetLifeSpan(TimeToReplicate);
}

void AEvacGrenade::MulticastExploded_Implementation(FVector Location)
{
	Mesh->SetHiddenInGame(true);
	// One that goes off in the air would fall on unseen, and its bounce would be heard.
	Movement->StopSimulating(FHitResult());
	if (!IsValid(Definition))
	{
		return;
	}
	if (IsValid(Definition->ExplosionSound))
	{
		UEvacAudioSettings::PlayAt(this, Definition->ExplosionSound, Location, 1.f, 1.f, UEvacAudioSettings::GetLoudAttenuation());
	}
	if (IsValid(Definition->ExplosionEffect) && GetNetMode() != NM_DedicatedServer)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Definition->ExplosionEffect, Location);
	}
	FEvacBlastTraces::Leave(GetWorld(), Location, Definition, this);
}
