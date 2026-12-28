#include "Waves/EvacSignalSmoke.h"

#include "Audio/EvacAudioSettings.h"
#include "Components/AudioComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Evac.h"
#include "EvacGameState.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "Sound/SoundBase.h"
#include "Waves/EvacHelicopter.h"
#include "Waves/EvacSignalSmokeDefinition.h"
#include "World/EvacMissionSubsystem.h"

namespace EvacSignalSmoke
{
	/** Parameter names of the Niagara system. */
	const FName SpawnName(TEXT("Spawn"));
	const FName WashName(TEXT("Wash"));
	const FName OpacityName(TEXT("Opacity"));

	/** On a map without a helicopter, the smoke thins out over the last seconds of the hold. */
	constexpr float NoHelicopterSeconds = 4.f;

	constexpr float ShortestFlight = 0.05f;

	/** Fade-in time of the hiss, s, and its lowest volume: at 0 the sound would stop. */
	constexpr float HissFadeIn = 0.6f;
	constexpr float LeastHiss = 0.001f;

	/** Bounce sounds of the can: lighter than a grenade. */
	constexpr FEvacBounceSound::FTuning Bounce = {
		.LoudestSpeed = 1000.f, .LoudestVolume = 0.9f, .LowestPitch = 1.05f, .HighestPitch = 1.2f
	};
}

FEvacSignalSmokePhase FEvacSignalSmokePhase::GetPhaseAt(const float SecondsToTouchdown, const float DescentSeconds)
{
	// Without a descent, the smoke disappears all at once at the touchdown.
	float Progress = SecondsToTouchdown > 0.f ? 0.f : 1.f;
	if (DescentSeconds > 0.f)
	{
		Progress = FMath::Clamp(1.f - SecondsToTouchdown / DescentSeconds, 0.f, 1.f);
	}
	FEvacSignalSmokePhase Phase;
	// The can stops first, the rotor blows apart what is left, and that thins out to nothing by the touchdown. The numbers are
	// shares of the descent time.
	Phase.Spawn = 1.f - FMath::SmoothStep(0.1f, 0.7f, Progress);
	Phase.Wash = FMath::SmoothStep(0.f, 0.6f, Progress);
	Phase.Opacity = 1.f - FMath::SmoothStep(0.4f, 1.f, Progress);
	return Phase;
}

FVector FEvacSignalSmokePhase::GetThrowVelocity(const FVector& From, const FVector& To, const float Seconds, const float GravityZ)
{
	const float Time = FMath::Max(Seconds, EvacSignalSmoke::ShortestFlight);
	return (To - From) / Time - FVector(0.f, 0.f, 0.5f * GravityZ * Time);
}

AEvacSignalSmoke::AEvacSignalSmoke()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	// The smoke is visible from anywhere around the pad.
	bAlwaysRelevant = true;
	SetReplicatingMovement(true);

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(5.f);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCanEverAffectNavigation(false);
	RootComponent = Collision;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->UpdatedComponent = Collision;
	Movement->bShouldBounce = true;
	Movement->OnProjectileBounce.AddDynamic(this, &AEvacSignalSmoke::OnBounce);
	// Make it stay where it lands: a low bounce, then it lies still.
	Movement->Bounciness = 0.2f;
	Movement->Friction = 0.9f;
	Movement->BounceVelocityStopSimulatingThreshold = 60.f;
	Movement->bRotationFollowsVelocity = false;
	Movement->bInitialVelocityInLocalSpace = false;
	Movement->InitialSpeed = 0.f;
	Movement->MaxSpeed = 0.f;

	// The smoke rises straight up no matter how the can lies.
	Smoke = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Smoke"));
	Smoke->SetupAttachment(Collision);
	Smoke->SetUsingAbsoluteRotation(true);
	Smoke->SetAutoActivate(false);

	Hiss = CreateDefaultSubobject<UAudioComponent>(TEXT("Hiss"));
	Hiss->SetupAttachment(Collision);
	Hiss->bAutoActivate = false;
}

void AEvacSignalSmoke::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvacSignalSmoke, Definition);
}

void AEvacSignalSmoke::PostNetReceiveVelocity(const FVector& NewVelocity)
{
	Super::PostNetReceiveVelocity(NewVelocity);
	// The engine does not pass it to the movement component, which flies the client's copy between two updates.
	Movement->Velocity = NewVelocity;
}

void AEvacSignalSmoke::Launch(const UEvacSignalSmokeDefinition* InDefinition, const FVector& Velocity)
{
	Definition = InDefinition;
	Movement->Velocity = Velocity;
	ApplyDefinition();
}

void AEvacSignalSmoke::BeginPlay()
{
	Super::BeginPlay();
	ApplyDefinition();
}

void AEvacSignalSmoke::OnRep_Definition()
{
	ApplyDefinition();
}

void AEvacSignalSmoke::ApplyDefinition()
{
	if (IsValid(Definition) && IsValid(Definition->Mesh))
	{
		Mesh->SetStaticMesh(Definition->Mesh);
	}
}

void AEvacSignalSmoke::OnBounce(const FHitResult& Hit, const FVector& ImpactVelocity)
{
	if (IsValid(Definition))
	{
		BounceSound.Play(this, Definition->BounceSounds, Hit.ImpactPoint, ImpactVelocity, EvacSignalSmoke::Bounce);
	}
}

void AEvacSignalSmoke::Light()
{
	bLit = true;
	if (GetNetMode() == NM_DedicatedServer || !IsValid(Definition))
	{
		return;
	}
	if (IsValid(Definition->LightSound))
	{
		UEvacAudioSettings::PlayAt(this, Definition->LightSound, GetActorLocation(), /*Volume=*/1.f, /*Pitch=*/1.f,
			UEvacAudioSettings::GetNearAttenuation());
	}
	if (IsValid(Definition->HissSound))
	{
		Hiss->AttenuationSettings = UEvacAudioSettings::GetNearAttenuation();
		Hiss->SetSound(Definition->HissSound);
		Hiss->FadeIn(EvacSignalSmoke::HissFadeIn);
	}
	if (IsValid(Definition->Smoke))
	{
		Smoke->SetAsset(Definition->Smoke);
		Smoke->Activate(/*bReset=*/true);
	}
	else
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: %s has no smoke, the pad is not marked"), *GetName(), *Definition->GetName());
	}
}

void AEvacSignalSmoke::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>();
	if (bOver || !IsValid(Definition) || !IsValid(GameState) || Age < Definition->FuseSeconds)
	{
		return;
	}
	const UEvacMissionSubsystem* Mission = UEvacMissionSubsystem::Get(this);
	const AEvacHelicopter* Helicopter = IsValid(Mission) ? Mission->GetHelicopter() : nullptr;
	const float Descent = IsValid(Helicopter) ? Helicopter->GetDescentSeconds() : EvacSignalSmoke::NoHelicopterSeconds;
	// A client that has not received the hold timer yet sees no hold running. The helicopter is still far away then, so show full
	// smoke.
	float ToTouchdown = Descent;
	if (GameState->IsHoldFinished())
	{
		ToTouchdown = 0.f;
	}
	else if (GameState->IsHoldRunning())
	{
		ToTouchdown = FMath::Max(GameState->GetHoldSecondsLeft(), 0.f);
	}
	const FEvacSignalSmokePhase Phase = FEvacSignalSmokePhase::GetPhaseAt(ToTouchdown, Descent);
	if (!bLit && Phase.Opacity > 0.f)
	{
		Light();
	}
	Smoke->SetVariableFloat(EvacSignalSmoke::SpawnName, Phase.Spawn);
	Smoke->SetVariableFloat(EvacSignalSmoke::WashName, Phase.Wash);
	Smoke->SetVariableFloat(EvacSignalSmoke::OpacityName, Phase.Opacity);
	Hiss->SetVolumeMultiplier(FMath::Max(Phase.Spawn, EvacSignalSmoke::LeastHiss));
	if (Phase.Opacity <= 0.f)
	{
		bOver = true;
		Smoke->DeactivateImmediate();
		Hiss->Stop();
		SetActorTickEnabled(false);
	}
}
