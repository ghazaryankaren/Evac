#include "Vehicle/EvacRunOverComponent.h"

#include "Audio/EvacAudioSettings.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacEnemyCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacDamageLibrary.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EvacWorldHelpers.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Sound/SoundBase.h"
#include "Vehicle/EvacVehicle.h"
#include "Vehicle/EvacVehicleDefinition.h"

namespace EvacRunOver
{
	/** Below this speed the vehicle neither hits nor pushes anyone. */
	constexpr float LeastSpeedKmh = 3.f;

	/** How far beyond the vehicle's path to look for characters, cm. */
	constexpr float Margin = 40.f;

	/** An enemy is hit again only after being out of the vehicle's reach for this long, s. */
	constexpr double HitInterval = 0.6;

	/** Minimum time between pushes of the same character, s. */
	constexpr double PushInterval = 1.0;

	static bool IsEnemy(const AEvacCharacter* Character)
	{
		return IsValid(Cast<AEvacEnemyCharacter>(Character));
	}

	/** Drops every entry at least Interval old, including those of destroyed characters. */
	static void DropOld(TMap<TWeakObjectPtr<AActor>, double>& Times, const double Now, const double Interval)
	{
		for (TMap<TWeakObjectPtr<AActor>, double>::TIterator It = Times.CreateIterator(); It; ++It)
		{
			if (Now - It.Value() >= Interval)
			{
				It.RemoveCurrent();
			}
		}
	}
}

UEvacRunOverComponent::UEvacRunOverComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	// Hit an enemy before physics brings the bodies together.
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	// For MulticastRunOver.
	SetIsReplicatedByDefault(true);
}

void UEvacRunOverComponent::BeginPlay()
{
	Super::BeginPlay();
	SetComponentTickEnabled(GetOwner()->HasAuthority());
}

AEvacVehicle* UEvacRunOverComponent::GetVehicle() const
{
	return CastChecked<AEvacVehicle>(GetOwner());
}

void UEvacRunOverComponent::TickComponent(const float DeltaTime, const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacRunOverComponent::TickComponent);
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const AEvacVehicle* Vehicle = GetVehicle();
	const UEvacVehicleDefinition* Definition = Vehicle->GetDefinition();
	const FVector Velocity = Vehicle->GetVelocity();
	const float SpeedKmh = Velocity.Size() * UE::Evac::CmPerSecondToKmh;
	if (!IsValid(Definition) || SpeedKmh < EvacRunOver::LeastSpeedKmh)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	EvacRunOver::DropOld(LastHit, Now, EvacRunOver::HitInterval);
	EvacRunOver::DropOld(LastPushed, Now, EvacRunOver::PushInterval);
	const FBoxSphereBounds Body = Vehicle->GetMesh()->CalcLocalBounds();
	const bool bHits = SpeedKmh >= Definition->RunOverSpeed;
	TArray<AEvacCharacter*> Struck;
	if (bHits)
	{
		Struck = HitEnemies(Body, Velocity, DeltaTime);
	}

	// Everyone else is pushed out of the way before the bumper: anyone at low speed, survivors, and enemies who survived the hit.
	// At hitting speed, an enemy not hit yet is left to the hit.
	const float PushSeconds = FMath::Max(Definition->RunOverPushLookAhead, 2.f * DeltaTime);
	const FVector PushReach = Velocity * PushSeconds + Velocity.GetSafeNormal() * EvacRunOver::Margin;
	for (AEvacCharacter* Character : FindPeopleAhead(Body, PushReach))
	{
		const bool bLeftToHit = bHits && EvacRunOver::IsEnemy(Character) && !Struck.Contains(Character);
		if (Character->IsDead() || bLeftToHit || LastPushed.Contains(Character))
		{
			continue;
		}
		LastPushed.Add(Character, Now);
		PushAside(Character, Body, Velocity);
	}
}

TArray<AEvacCharacter*> UEvacRunOverComponent::HitEnemies(const FBoxSphereBounds& Body, const FVector& Velocity,
	const float DeltaSeconds)
{
	// Search as far ahead as the vehicle travels in this time (at least two frames), plus the distance an enemy running at it
	// covers in the same time, s.
	constexpr float LeastHitSeconds = 0.12f;
	const float HitSeconds = FMath::Max(LeastHitSeconds, 2.f * DeltaSeconds);
	const float EnemyWay = GetVehicle()->GetDefinition()->RunOverEnemyApproachSpeed * HitSeconds;
	const FVector HitReach = Velocity * HitSeconds + Velocity.GetSafeNormal() * (EvacRunOver::Margin + EnemyWay);
	TArray<AEvacCharacter*> Struck;
	for (AEvacCharacter* Character : FindPeopleAhead(Body, HitReach))
	{
		if (EvacRunOver::IsEnemy(Character))
		{
			HitEnemy(Character, Velocity);
			Struck.Add(Character);
		}
	}
	return Struck;
}

TArray<AEvacCharacter*> UEvacRunOverComponent::FindPeopleAhead(const FBoxSphereBounds& Body, const FVector& Ahead) const
{
	// The box is this much wider than the body on every side, cm.
	constexpr float Wider = 30.f;
	const AEvacVehicle* Vehicle = GetVehicle();
	const FVector Center = Vehicle->GetMesh()->GetComponentTransform().TransformPosition(Body.Origin) + Ahead * 0.5f;
	const FVector LocalAhead = Vehicle->GetActorQuat().UnrotateVector(Ahead).GetAbs();
	const FVector Extent = Body.BoxExtent + LocalAhead * 0.5f + FVector(Wider, Wider, 0.f);
	TArray<FOverlapResult> Overlaps;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacRunOver), /*bInTraceComplex=*/false, Vehicle);
	const FCollisionObjectQueryParams Walls(ECC_WorldStatic);
	const FVector Middle = Vehicle->GetMesh()->GetComponentTransform().TransformPosition(Body.Origin);
	GetWorld()->OverlapMultiByObjectType(Overlaps, Center, Vehicle->GetActorQuat(), FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeBox(Extent), Params);
	TArray<AEvacCharacter*> People;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AEvacCharacter* Character = Cast<AEvacCharacter>(Overlap.GetActor());
		if (IsValid(Character)
			&& !Character->IsDead()
			&& Character != Vehicle->GetDriver()
			&& Character != Vehicle->GetPassenger()
			&& !Character->IsInVehicle()
			&& !GetWorld()->LineTraceTestByObjectType(Middle, Character->GetActorLocation(), Walls, Params))
		{
			People.AddUnique(Character);
		}
	}
	return People;
}

void UEvacRunOverComponent::HitEnemy(AEvacCharacter* Enemy, const FVector& Velocity)
{
	AEvacVehicle* Vehicle = GetVehicle();
	const UEvacVehicleDefinition* Definition = Vehicle->GetDefinition();
	if (!IsValid(Enemy) || !IsValid(Definition))
	{
		return;
	}
	const bool bSameTouch = LastHit.Contains(Enemy);
	LastHit.Add(Enemy, GetWorld()->GetTimeSeconds());
	if (bSameTouch)
	{
		return;
	}
	// The trace of the hit starts this far in front of the enemy, cm: the hit reaction picks its side from the trace start.
	constexpr float BlowLength = 100.f;
	// The speed is sent in one byte.
	constexpr int32 FastestSent = 255;
	const float SpeedKmh = Velocity.Size() * UE::Evac::CmPerSecondToKmh;
	const FVector Direction = Velocity.GetSafeNormal();
	const FVector Location = Enemy->GetActorLocation();
	FHitResult Hit(Enemy, nullptr, Location, -Direction);
	Hit.TraceStart = Location - Direction * BlowLength;
	Hit.TraceEnd = Location;
	AEvacSurvivorCharacter* Driver = Vehicle->GetDriver();
	AActor* Source = IsValid(Driver) ? static_cast<AActor*>(Driver) : static_cast<AActor*>(Vehicle);
	UEvacDamageLibrary::ApplyDamage(Source, Enemy, SpeedKmh * Definition->RunOverDamagePerKmh, Hit);
	MulticastRunOver(Location, static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(SpeedKmh), 0, FastestSent)));
}

void UEvacRunOverComponent::PushAside(AEvacCharacter* Character, const FBoxSphereBounds& Body, const FVector& Velocity) const
{
	const AEvacVehicle* Vehicle = GetVehicle();
	const UEvacVehicleDefinition* Definition = Vehicle->GetDefinition();
	if (!IsValid(Character) || !IsValid(Definition))
	{
		return;
	}
	// The push is slightly stronger than calculated, up to this maximum speed.
	constexpr float PushReserve = 1.2f;
	constexpr float FastestPush = 1200.f;
	const FVector Right = Vehicle->GetActorRightVector();
	const FVector ToCharacter = Character->GetActorLocation() - Vehicle->GetMesh()->GetComponentTransform().TransformPosition(Body.Origin);
	const float Across = FVector::DotProduct(ToCharacter, Right);
	const float Radius = Character->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float ToClear = FMath::Max(0.f, Body.BoxExtent.Y + Radius + EvacRunOver::Margin - FMath::Abs(Across));
	// In the air the movement component slows the pushed character down. This is the speed that runs out just past the side of
	// the body: v = sqrt(2 * a * d).
	const float Braking = FMath::Max(Character->GetCharacterMovement()->BrakingDecelerationFalling, 1.f);
	const float NeededSpeed = PushReserve * FMath::Sqrt(2.f * Braking * ToClear);
	const float SideSpeed = FMath::Clamp(NeededSpeed, Definition->RunOverPushSpeed, FastestPush);
	const FVector Side = Right * (Across >= 0.f ? 1.f : -1.f);
	const FVector Along = FVector(Velocity.X, Velocity.Y, 0.f) * 0.5f;
	Character->LaunchCharacter(Side * SideSpeed + Along + FVector(0.f, 0.f, Definition->RunOverPushHop), /*bXYOverride=*/true,
		/*bZOverride=*/true);
}

void UEvacRunOverComponent::MulticastRunOver_Implementation(FVector_NetQuantize At, uint8 Kmh)
{
	const UEvacVehicleDefinition* Definition = GetVehicle()->GetDefinition();
	if (!IsValid(Definition) || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// At twice RunOverSpeed the sound is this much louder. The pitch varies between these.
	constexpr float LoudestShare = 1.5f;
	constexpr float LowestPitch = 0.92f;
	constexpr float HighestPitch = 1.06f;
	const FVector2f Speeds(Definition->RunOverSpeed, Definition->RunOverSpeed * 2.f);
	const float Louder = FMath::GetMappedRangeValueClamped(Speeds, FVector2f(1.f, LoudestShare), static_cast<float>(Kmh));
	const float Volume = Definition->RunOverVolume * Louder;
	for (const TArray<TObjectPtr<USoundBase>>* Layer : { &Definition->RunOverBodySounds, &Definition->RunOverMetalSounds })
	{
		// Audible as far as a gunshot: the driver's camera is so far from the bumper that a sound with near attenuation would be
		// lost.
		UEvacAudioSettings::PlayAt(GetOwner(), UEvacAudioSettings::PickOne(*Layer), At, Volume,
			FMath::FRandRange(LowestPitch, HighestPitch), UEvacAudioSettings::GetLoudAttenuation());
	}
}
