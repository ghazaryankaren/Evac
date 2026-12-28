#include "Vehicle/EvacTurretComponent.h"

#include "Audio/EvacAudioSettings.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacBlood.h"
#include "Combat/EvacDamageLibrary.h"
#include "Combat/EvacShotEffects.h"
#include "Combat/EvacShotRules.h"
#include "Combat/EvacShotTrace.h"
#include "Combat/EvacStrike.h"
#include "Components/AudioComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EnhancedPlayerInput.h"
#include "Evac.h"
#include "EvacGameState.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Perception/AISense_Hearing.h"
#include "Sound/SoundBase.h"
#include "Vehicle/EvacTurretDefinition.h"
#include "Vehicle/EvacTurretLinkComponent.h"
#include "Vehicle/EvacVehicle.h"

namespace EvacTurret
{
	/** The gunner reports the aim this often, s, if it has moved at least this far, degrees. */
	constexpr float AimReportInterval = 0.05f;
	constexpr float AimReportStep = 0.15f;

	/** How fast the barrel on other machines catches up with the received aim, per second. */
	constexpr float AimEaseSpeed = 14.f;

	/**
	 * An object under the crosshair closer to the pivot than this gives no direction, cm: the gun points where the camera does.
	 */
	constexpr float NearestAim = 250.f;

	/** The server considers the gun stopped after this long without a shot, s. The cease-fire report may still be on its way. */
	constexpr double FiringTimeout = 0.35;

	/** A frame longer than the fire interval makes up for the missed shots, up to this many. */
	constexpr int32 MaxShotsPerFrame = 3;

	constexpr float ShortestInterval = 0.02f;

	/** The server's trace for an object goes this far past the reported location, cm. */
	constexpr float ThingReach = 60.f;

	/** Interpolation speeds of the barrel spin. Below LeastSpin the barrels stop. */
	constexpr float SpinUpSpeed = 12.f;
	constexpr float SpinDownSpeed = 2.f;
	constexpr float LeastSpin = 5.f;

	/** The barrel glow updates in steps of this share of the heat. */
	constexpr float GlowStep = 0.01f;

	/** Fade-out time of an old shot sound when too many are playing, s. */
	constexpr float ShotSoundFade = 0.08f;

	/** The pitch varies a little, so that shots do not all sound the same. */
	constexpr float MinShotPitch = 0.97f;
	constexpr float MaxShotPitch = 1.03f;
	constexpr float MinImpactPitch = 0.95f;
	constexpr float MaxImpactPitch = 1.05f;

	/** A bullet hitting the world is quieter than one hitting a body. */
	constexpr float WorldImpactVolume = 0.8f;

	const FName HeatParameter(TEXT("Heat"));

	FRotator Unpack(const uint16 Yaw, const uint16 Pitch)
	{
		return FRotator(FRotator::NormalizeAxis(FRotator::DecompressAxisFromShort(Pitch)),
			FRotator::NormalizeAxis(FRotator::DecompressAxisFromShort(Yaw)), 0.f);
	}

	bool IsPlayerIn(const AEvacSurvivorCharacter* Character)
	{
		return IsValid(Character) && !Character->IsBot() && !Character->IsDead();
	}
}

UEvacTurretComponent::UEvacTurretComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// Tick after the vehicle's body has moved in this frame, because the barrel turns relative to where the vehicle is now.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	SetIsReplicatedByDefault(true);
}

void UEvacTurretComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UEvacTurretComponent, State);
}

void UEvacTurretComponent::BeginPlay()
{
	Super::BeginPlay();
	ApplyDefinition();
	if (!IsValid(Definition))
	{
		SetComponentTickEnabled(false);
	}
	else if (!IsValid(FireAction))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: its gun %s has no fire action, nobody can fire it"),
			*GetNameSafe(GetOwner()), *Definition->GetName());
	}
}

AEvacVehicle* UEvacTurretComponent::GetVehicle() const
{
	return CastChecked<AEvacVehicle>(GetOwner());
}

AEvacSurvivorCharacter* UEvacTurretComponent::GetGunner() const
{
	const AEvacVehicle* Vehicle = GetVehicle();
	if (!IsValid(Definition))
	{
		return nullptr;
	}
	FEvacTurretRules::FPlayers Players;
	Players.bDrives = EvacTurret::IsPlayerIn(Vehicle->GetDriver());
	Players.bRides = EvacTurret::IsPlayerIn(Vehicle->GetPassenger());
	switch (FEvacTurretRules::ChooseGunner(Players))
	{
	case EEvacTurretGunner::Driver:
		return Vehicle->GetDriver();
	case EEvacTurretGunner::Passenger:
		return Vehicle->GetPassenger();
	default:
		return nullptr;
	}
}

APlayerController* UEvacTurretComponent::GetGunnerController() const
{
	const AEvacVehicle* Vehicle = GetVehicle();
	const AEvacSurvivorCharacter* Gunner = GetGunner();
	if (!IsValid(Gunner))
	{
		return nullptr;
	}
	return Cast<APlayerController>(Gunner == Vehicle->GetDriver() ? Vehicle->GetController() : Gunner->GetController());
}

UEvacTurretComponent* UEvacTurretComponent::FindMannedBy(const APlayerController* Player)
{
	const APawn* Pawn = IsValid(Player) ? Player->GetPawn() : nullptr;
	const AEvacVehicle* Vehicle = Cast<AEvacVehicle>(Pawn);
	if (const AEvacSurvivorCharacter* Character = Cast<AEvacSurvivorCharacter>(Pawn))
	{
		Vehicle = Cast<AEvacVehicle>(Character->GetCurrentVehicle());
	}
	UEvacTurretComponent* Turret = IsValid(Vehicle) ? Vehicle->GetTurret() : nullptr;
	const bool bManned = IsValid(Turret) && Turret->GetGunnerController() == Player;
	return bManned ? Turret : nullptr;
}

float UEvacTurretComponent::GetTurretHeat(const APlayerController* Player)
{
	const UEvacTurretComponent* Turret = FindMannedBy(Player);
	return IsValid(Turret) ? Turret->Heat.Heat : 0.f;
}

bool UEvacTurretComponent::IsTurretOverheated(const APlayerController* Player)
{
	const UEvacTurretComponent* Turret = FindMannedBy(Player);
	return IsValid(Turret) && Turret->Heat.bOverheated;
}

void UEvacTurretComponent::SetMeshes(UPoseableMeshComponent* InGun, UStaticMeshComponent* InPost)
{
	Gun = InGun;
	Post = InPost;
	ApplyDefinition();
}

void UEvacTurretComponent::ApplyDefinition()
{
	if (IsValid(Definition))
	{
		SetRelativeLocation(Definition->PivotLocation);
	}
	if (IsValid(Gun))
	{
		USkeletalMesh* Mesh = IsValid(Definition) ? Definition->Mesh.Get() : nullptr;
		if (Gun->GetSkinnedAsset() != Mesh)
		{
			Gun->SetSkinnedAssetAndUpdate(Mesh);
		}
		if (IsValid(Definition) && IsValid(Definition->GunMaterial))
		{
			Gun->SetMaterial(0, Definition->GunMaterial);
			ShownHeat = -1.f;
		}
		if (IsValid(Definition))
		{
			Gun->SetRelativeTransform(Definition->MeshOffset);
		}
	}
	if (IsValid(Post))
	{
		Post->SetStaticMesh(IsValid(Definition) ? Definition->PostMesh.Get() : nullptr);
		if (IsValid(Definition))
		{
			Post->SetRelativeTransform(Definition->PostOffset);
			if (IsValid(Definition->PostMaterial))
			{
				Post->SetMaterial(0, Definition->PostMaterial);
			}
		}
	}
}

void UEvacTurretComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!IsValid(Definition))
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	AEvacSurvivorCharacter* Gunner = GetGunner();
	if (Gunner != LastGunner.Get())
	{
		StartWithGunner(Gunner);
		UE_LOG(LogEvac, Verbose, TEXT("Event: OnGunnerChanged %s %s"), *GetNameSafe(GetOwner()), *GetNameSafe(Gunner));
		OnGunnerChanged.Broadcast();
	}

	const APlayerController* Player = GetGunnerController();
	const bool bMine = IsValid(Player) && Player->IsLocalController();
	bool bFiring = false;
	if (bMine)
	{
		AimAtCrosshair(Player, DeltaTime);
		bTriggerHeld = IsTriggerHeld(Player);
		bFiring = bTriggerHeld && !Heat.bOverheated;
		if (bWasFiring && !bFiring)
		{
			SendCeaseFire();
		}
		bWasFiring = bFiring;
	}
	else
	{
		FollowAim(DeltaTime);
		// On the server this also tracks the heat that a remote gunner's shots are checked against.
		bFiring = State.bFiring;
	}

	const FEvacTurretRules::FHeatRates Rates = { Definition->OverheatSeconds, Definition->CoolSeconds, Definition->CooledShare };
	FEvacTurretRules::AdvanceHeat(Heat, bFiring, DeltaTime, Rates);
	// Update the gun before the shots, because the flash and the tracer start at this frame's muzzle.
	UpdateLook(DeltaTime);
	UpdateGlow();

	if (bFiring)
	{
		// Tapping the button must not fire faster than holding it.
		NextShotTime = FMath::Max(NextShotTime, Now - DeltaTime);
		for (int32 Shot = 0; Shot < EvacTurret::MaxShotsPerFrame && NextShotTime <= Now; ++Shot)
		{
			FireShot(/*bReport=*/bMine);
			NextShotTime += FMath::Max(Definition->FireInterval, EvacTurret::ShortestInterval);
		}
	}
	else if (bMine)
	{
		SendAim();
	}
}

void UEvacTurretComponent::FollowAim(const float DeltaTime)
{
	const double SinceShot = GetWorld()->GetTimeSeconds() - LastShotTime;
	if (GetOwner()->HasAuthority() && State.bFiring && SinceShot > EvacTurret::FiringTimeout)
	{
		SetFiringState(false);
	}
	const float Share = 1.f - FMath::Exp(-EvacTurret::AimEaseSpeed * DeltaTime);
	Aim = FEvacTurretRules::EaseToward(Aim, EvacTurret::Unpack(State.Yaw, State.Pitch), Share, Definition->YawLimit);
}

void UEvacTurretComponent::StartWithGunner(AEvacSurvivorCharacter* NewGunner)
{
	LastGunner = NewGunner;
	bTriggerHeld = false;
	bWasFiring = false;
	bWaitForRelease = true;
	if (!GetOwner()->HasAuthority())
	{
		return;
	}
	UE_LOG(LogEvac, Log, TEXT("%s: at the gun now %s"), *GetNameSafe(GetOwner()), *GetNameSafe(NewGunner));
	ShotBudget = IsValid(Definition) ? FEvacShotRules::GetMaxShotBudget(Definition->FireInterval) : 0.f;
	LastShotTime = GetWorld()->GetTimeSeconds();
	SetFiringState(false);
	if (!IsValid(NewGunner))
	{
		// With no gunner the gun swings back over the nose.
		SetAimState(/*Yaw=*/0, /*Pitch=*/0);
	}
	// The link has normally existed since the player joined.
	UEvacTurretLinkComponent::Ensure(GetGunnerController());
}

void UEvacTurretComponent::IgnoreVehicle(FCollisionQueryParams& OutParams) const
{
	OutParams.AddIgnoredActor(GetOwner());
	const AEvacVehicle* Vehicle = GetVehicle();
	for (const AEvacSurvivorCharacter* Occupant : { Vehicle->GetDriver(), Vehicle->GetPassenger() })
	{
		if (IsValid(Occupant))
		{
			OutParams.AddIgnoredActor(Occupant);
		}
	}
}

bool UEvacTurretComponent::TraceShot(FHitResult& OutHit, const FVector& InStart, const FVector& InEnd) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacTurretShot), /*bInTraceComplex=*/false);
	IgnoreVehicle(Params);
	return FEvacShotTrace::FindStop(GetWorld(), OutHit, InStart, InEnd, FEvacShotTrace::GetShotObjects(), Params);
}

FVector UEvacTurretComponent::GetAimDirection() const
{
	return GetComponentQuat().RotateVector(Aim.Vector());
}

void UEvacTurretComponent::AimAtCrosshair(const APlayerController* Player, const float DeltaTime)
{
	if (!IsValid(Player))
	{
		return;
	}
	FVector View;
	FRotator Look;
	Player->GetPlayerViewPoint(View, Look);
	const FVector Direction = Look.Vector();
	const FVector Pivot = GetComponentLocation();
	// The trace starts level with the gun, so that it cannot aim at anything between the camera and the vehicle.
	const FVector Start = View + Direction * FMath::Max(FVector::DotProduct(Pivot - View, Direction), 0.0);
	const FVector End = Start + Direction * Definition->Range;
	FHitResult Hit;
	const FVector Point = TraceShot(Hit, Start, End) ? FVector(Hit.ImpactPoint) : End;

	FVector ToPoint = Point - Pivot;
	if (ToPoint.SizeSquared() < FMath::Square(EvacTurret::NearestAim))
	{
		ToPoint = Direction;
	}
	const FRotator Free = GetComponentQuat().UnrotateVector(ToPoint).Rotation();
	const FRotator Wanted = FEvacTurretRules::ClampAim(Free, Definition->YawLimit, Definition->MinPitch, Definition->MaxPitch);
	Aim = FEvacTurretRules::TurnToward(Aim, Wanted, Definition->TurnSpeed * DeltaTime, Definition->YawLimit);
}

bool UEvacTurretComponent::IsTriggerHeld(const APlayerController* Player)
{
	if (!IsValid(Player))
	{
		return false;
	}
	// The value depends only on the mapping contexts, so whatever would stop a bound action, such as the end of the match, is
	// checked here.
	const UEnhancedPlayerInput* Input = Cast<UEnhancedPlayerInput>(Player->PlayerInput);
	const bool bDown = IsValid(Input) && IsValid(FireAction) && Input->GetActionValue(FireAction).Get<bool>();
	if (!bDown)
	{
		bWaitForRelease = false;
		return false;
	}
	const AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>();
	const bool bMatchOver = IsValid(GameState) && GameState->IsMatchOver();
	// While the cursor is shown, clicks go to the menu.
	return !bWaitForRelease && !Player->ShouldShowMouseCursor() && !bMatchOver;
}

void UEvacTurretComponent::FireShot(const bool bReport)
{
	const FVector Start = GetComponentLocation();
	const FVector Direction = FMath::VRandCone(GetAimDirection(), FMath::DegreesToRadians(Definition->Spread));
	const FVector End = Start + Direction * Definition->Range;
	FHitResult Hit;
	const bool bHit = TraceShot(Hit, Start, End);
	const FVector Place = bHit ? FVector(Hit.ImpactPoint) : End;
	ShowShot(Place, bHit ? &Hit : nullptr);
	if (!bReport)
	{
		return;
	}

	FEvacTurretShot Shot;
	Shot.Yaw = FRotator::CompressAxisToShort(Aim.Yaw);
	Shot.Pitch = FRotator::CompressAxisToShort(Aim.Pitch);
	Shot.Target = bHit ? Cast<AEvacCharacter>(Hit.GetActor()) : nullptr;
	Shot.Place = Place;
	if (IsValid(Shot.Target))
	{
		Shot.Part = FEvacBodyParts::Find(Shot.Target, Start, Direction);
	}
	APlayerController* Player = GetGunnerController();
	if (GetOwner()->HasAuthority())
	{
		AcceptShot(Player, Shot);
	}
	else if (UEvacTurretLinkComponent* Link = IsValid(Player) ? Player->FindComponentByClass<UEvacTurretLinkComponent>() : nullptr)
	{
		Link->ServerShot(this, Shot);
		SentYaw = Shot.Yaw;
		SentPitch = Shot.Pitch;
	}
}

void UEvacTurretComponent::SendAim()
{
	const double Now = GetWorld()->GetTimeSeconds();
	const FRotator Sent = EvacTurret::Unpack(SentYaw, SentPitch);
	const bool bMoved = FMath::Abs(FMath::FindDeltaAngleDegrees(Sent.Yaw, Aim.Yaw)) > EvacTurret::AimReportStep
		|| FMath::Abs(FMath::FindDeltaAngleDegrees(Sent.Pitch, Aim.Pitch)) > EvacTurret::AimReportStep;
	if (!bMoved || Now < NextAimReport)
	{
		return;
	}
	NextAimReport = Now + EvacTurret::AimReportInterval;
	SentYaw = FRotator::CompressAxisToShort(Aim.Yaw);
	SentPitch = FRotator::CompressAxisToShort(Aim.Pitch);
	APlayerController* Player = GetGunnerController();
	if (GetOwner()->HasAuthority())
	{
		AcceptAim(Player, SentYaw, SentPitch);
	}
	else if (UEvacTurretLinkComponent* Link = IsValid(Player) ? Player->FindComponentByClass<UEvacTurretLinkComponent>() : nullptr)
	{
		Link->ServerAim(this, SentYaw, SentPitch);
	}
}

void UEvacTurretComponent::SendCeaseFire()
{
	APlayerController* Player = GetGunnerController();
	if (GetOwner()->HasAuthority())
	{
		AcceptCeaseFire(Player);
	}
	else if (UEvacTurretLinkComponent* Link = IsValid(Player) ? Player->FindComponentByClass<UEvacTurretLinkComponent>() : nullptr)
	{
		Link->ServerCeaseFire(this);
	}
}

void UEvacTurretComponent::SetAimState(const uint16 Yaw, const uint16 Pitch)
{
	State.Yaw = Yaw;
	State.Pitch = Pitch;
}

void UEvacTurretComponent::SetFiringState(const bool bFiring)
{
	State.bFiring = bFiring;
}

void UEvacTurretComponent::AcceptAim(const APlayerController* From, const uint16 Yaw, const uint16 Pitch)
{
	if (!IsValid(Definition) || !IsValid(From) || From != GetGunnerController())
	{
		return;
	}
	const FRotator Reported = EvacTurret::Unpack(Yaw, Pitch);
	const FRotator Allowed = FEvacTurretRules::ClampAim(Reported, Definition->YawLimit, Definition->MinPitch, Definition->MaxPitch);
	SetAimState(FRotator::CompressAxisToShort(Allowed.Yaw), FRotator::CompressAxisToShort(Allowed.Pitch));
}

void UEvacTurretComponent::AcceptCeaseFire(const APlayerController* From)
{
	if (IsValid(From) && From == GetGunnerController())
	{
		SetFiringState(false);
	}
}

void UEvacTurretComponent::AcceptShot(const APlayerController* From, const FEvacTurretShot& Shot)
{
	AEvacSurvivorCharacter* Gunner = GetGunner();
	if (!IsValid(Definition) || !IsValid(Gunner) || !IsValid(From) || From != GetGunnerController())
	{
		UE_LOG(LogEvac, Verbose, TEXT("%s: shot refused, %s does not man the gun"), *GetNameSafe(GetOwner()), *GetNameSafe(From));
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const float Since = static_cast<float>(Now - LastShotTime);
	LastShotTime = Now;
	if (!FEvacShotRules::TakeShot(ShotBudget, Since, Definition->FireInterval, FEvacShotRules::GetMaxShotBudget(Definition->FireInterval)))
	{
		UE_LOG(LogEvac, Verbose, TEXT("%s: shot refused, %.3f s after the last one"), *GetNameSafe(GetOwner()), Since);
		return;
	}
	// From here on the gun counts as firing, which also heats it on the server.
	AcceptAim(From, Shot.Yaw, Shot.Pitch);
	SetFiringState(true);
	if (!FEvacTurretRules::CanAcceptHeat(Heat, Definition->CooledShare))
	{
		UE_LOG(LogEvac, Verbose, TEXT("%s: shot refused, the gun is at %.2f of its heat"), *GetNameSafe(GetOwner()), Heat.Heat);
		return;
	}
	// Enemies hear the shot just like a rifle's.
	UAISense_Hearing::ReportNoiseEvent(GetWorld(), GetComponentLocation(), /*Loudness=*/1.f, Gunner, /*MaxRange=*/0.f, NAME_None);
	Gunner->RecordShot(HurtIfPlausible(Gunner, Shot));
	StrikeThing(Gunner, Shot);
}

bool UEvacTurretComponent::HurtIfPlausible(AEvacSurvivorCharacter* Gunner, const FEvacTurretShot& Shot) const
{
	AEvacCharacter* Target = Shot.Target;
	if (!IsValid(Gunner) || !IsValid(Target) || Target == Gunner || Target->IsDead())
	{
		return false;
	}
	const FVector Pivot = GetComponentLocation();
	const FVector Place = Shot.Place;
	if (!IsHitPossible(Target, Place))
	{
		UE_LOG(LogEvac, Verbose, TEXT("%s: hit on %s at %s refused"),
			*GetNameSafe(GetOwner()), *Target->GetName(), *Place.ToCompactString());
		return false;
	}
	FHitResult Hit(Target, nullptr, Place, (Pivot - Place).GetSafeNormal());
	Hit.TraceStart = Pivot;
	Hit.TraceEnd = Place;
	const float Damage = Definition->Damage * Definition->BodyParts.Get(FEvacBodyParts::Check(Target, Shot.Part, Place));
	return UEvacDamageLibrary::ApplyDamage(Gunner, Target, Damage, Hit) && Target->GetTeam() != Gunner->GetTeam();
}

bool UEvacTurretComponent::IsOnAim(const FVector& Place) const
{
	// The aim of this shot, relative to the vehicle's position on the server.
	const FVector Direction = GetComponentQuat().RotateVector(EvacTurret::Unpack(State.Yaw, State.Pitch).Vector());
	const float MaxAngle = Definition->Spread + Definition->AimTolerance;
	return FEvacTurretRules::IsHitPlausible(GetComponentLocation(), Direction, Place, Definition->Range, MaxAngle,
		Definition->PositionSlack);
}

bool UEvacTurretComponent::IsHitPossible(const AEvacCharacter* Target, const FVector& Place) const
{
	if (!IsValid(Target) || !FEvacShotRules::IsAtTarget(Target->GetActorLocation(), Place) || !IsOnAim(Place))
	{
		return false;
	}
	const FVector Pivot = GetComponentLocation();
	// No wall may stand in between. Doors do not count, see UEvacGameplayAbility_Fire::HasClearLine.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacTurretCheck), /*bInTraceComplex=*/false);
	IgnoreVehicle(Params);
	Params.AddIgnoredActor(Target);
	FHitResult Blocker;
	return !FEvacShotTrace::FindStop(GetWorld(), Blocker, Pivot, Place, FCollisionObjectQueryParams(ECC_WorldStatic), Params);
}

void UEvacTurretComponent::StrikeThing(AEvacSurvivorCharacter* Gunner, const FEvacTurretShot& Shot) const
{
	const FVector Place = Shot.Place;
	if (!IsValid(Gunner) || IsValid(Shot.Target) || !IsOnAim(Place))
	{
		return;
	}
	// The server runs its own trace, as far as the shot went and a little beyond.
	const FVector Pivot = GetComponentLocation();
	const FVector Direction = (Place - Pivot).GetSafeNormal();
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacTurretThing), /*bInTraceComplex=*/false);
	IgnoreVehicle(Params);
	FHitResult Hit;
	const FVector End = Place + Direction * EvacTurret::ThingReach;
	if (FEvacShotTrace::FindStop(GetWorld(), Hit, Pivot, End, Objects, Params))
	{
		FEvacStrike::FBullet Bullet;
		Bullet.Momentum = FEvacStrike::TurretMomentum;
		Bullet.BlockDamage = Definition->Damage;
		Bullet.Damage = Definition->Damage;
		Bullet.By = Gunner;
		FEvacStrike::Strike(Hit, Direction, Bullet);
	}
}

void UEvacTurretComponent::UpdateGlow()
{
	// The barrels are reddest at the moment the gun overheats, and fade as it cools down.
	const float Wanted = FMath::Clamp(Heat.Heat, 0.f, 1.f);
	// The last step down to zero is always applied, however small.
	const bool bGoesOut = Wanted <= 0.f && ShownHeat > 0.f;
	const bool bLooksTheSame = FMath::Abs(Wanted - ShownHeat) < EvacTurret::GlowStep && !bGoesOut;
	if (!IsValid(Gun) || GetNetMode() == NM_DedicatedServer || bLooksTheSame)
	{
		return;
	}
	ShownHeat = Wanted;
	Gun->SetScalarParameterValueOnMaterials(EvacTurret::HeatParameter, Wanted);
}

void UEvacTurretComponent::UpdateLook(const float DeltaTime)
{
	if (!IsValid(Gun) || !IsValid(Gun->GetSkinnedAsset()))
	{
		return;
	}
	Gun->SetRelativeTransform(Definition->MeshOffset * FTransform(Aim));

	const FName Bone = Definition->BarrelBone;
	if (Bone.IsNone() || Definition->BarrelSpinSpeed <= 0.f || Gun->GetBoneIndex(Bone) == INDEX_NONE)
	{
		return;
	}
	if (!bBarrelKnown)
	{
		// Until the mesh has its bones, this would return the origin of the mesh.
		if (!Gun->RequiredBones.IsValid())
		{
			return;
		}
		BarrelRest = Gun->GetBoneTransformByName(Bone, EBoneSpaces::ComponentSpace);
		bBarrelKnown = true;
	}
	// Spins up quickly with the first shots, and slowly down after the last.
	const bool bSpinning = bWasFiring || State.bFiring;
	const float WantedSpeed = bSpinning ? Definition->BarrelSpinSpeed : 0.f;
	SpinSpeed = FMath::FInterpTo(SpinSpeed, WantedSpeed, DeltaTime, bSpinning ? EvacTurret::SpinUpSpeed : EvacTurret::SpinDownSpeed);
	if (SpinSpeed < EvacTurret::LeastSpin)
	{
		return;
	}
	SpinAngle = FMath::Fmod(SpinAngle + SpinSpeed * DeltaTime, 360.f);
	const FVector Axis = Definition->BarrelAxis.GetSafeNormal(UE_SMALL_NUMBER, FVector::YAxisVector);
	const FQuat Spin(Axis, FMath::DegreesToRadians(SpinAngle));
	FTransform Turned = BarrelRest;
	Turned.SetRotation(Spin * BarrelRest.GetRotation());
	Gun->SetBoneTransformByName(Bone, Turned, EBoneSpaces::ComponentSpace);
}

void UEvacTurretComponent::PlayShotSound(const bool bHasMuzzle)
{
	if (!IsValid(Definition->ShotSound))
	{
		return;
	}
	ShotSounds.RemoveAll([](const TObjectPtr<UAudioComponent>& Sound)
	{
		return !IsValid(Sound) || !Sound->IsPlaying();
	});
	while (ShotSounds.Num() >= FMath::Max(Definition->MaxShotSounds, 1))
	{
		ShotSounds[0]->FadeOut(EvacTurret::ShotSoundFade, /*FadeVolumeLevel=*/0.f);
		ShotSounds.RemoveAt(0);
	}
	USceneComponent* Parent = IsValid(Gun) ? static_cast<USceneComponent*>(Gun.Get()) : this;
	const FName Socket = bHasMuzzle ? Definition->MuzzleSocket : NAME_None;
	const float Pitch = FMath::FRandRange(EvacTurret::MinShotPitch, EvacTurret::MaxShotPitch);
	if (UAudioComponent* Sound = UGameplayStatics::SpawnSoundAttached(Definition->ShotSound, Parent, Socket, FVector::ZeroVector,
			EAttachLocation::SnapToTarget, /*bStopWhenAttachedToDestroyed=*/false, Definition->ShotVolume, Pitch, /*StartTime=*/0.f,
			UEvacAudioSettings::GetLoudAttenuation()))
	{
		ShotSounds.Add(Sound);
	}
}

void UEvacTurretComponent::ShowShot(const FVector& Place, const FHitResult* Hit)
{
	namespace Effects = UE::Evac::ShotEffects;
	UWorld* World = GetWorld();
	if (!IsValid(World) || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const bool bHasMuzzle = IsValid(Gun) && Gun->DoesSocketExist(Definition->MuzzleSocket);
	const FVector Muzzle = bHasMuzzle ? Gun->GetSocketLocation(Definition->MuzzleSocket) : GetComponentLocation();
	const FVector Direction = (Place - Muzzle).GetSafeNormal();
	if (bHasMuzzle)
	{
		Effects::ShowFlash(Definition->MuzzleFlash, Gun, Definition->MuzzleSocket, Direction);
	}
	PlayShotSound(bHasMuzzle);
	Effects::ShowTracer(World, Definition->Tracer, Muzzle, Place);
	if (Hit == nullptr)
	{
		return;
	}
	const bool bBody = IsValid(Cast<AEvacCharacter>(Hit->GetActor()));
	const FVector Normal = Hit->ImpactNormal.IsNearlyZero() ? -Direction : FVector(Hit->ImpactNormal);
	AEvacSurvivorCharacter* Gunner = GetGunner();
	if (Definition->Blood.bEnabled && FEvacBlood::ShouldDrawBlood(Gunner, Hit->GetActor()))
	{
		Definition->Blood.Spill(World, Gunner, Place, Normal, Direction);
	}
	else
	{
		Effects::ShowImpact(World, bBody ? Definition->CharacterImpact : Definition->WorldImpact, Muzzle, Place, Normal);
	}
	if (USoundBase* Sound = UEvacAudioSettings::PickOne(bBody ? Definition->CharacterImpactSounds : Definition->WorldImpactSounds))
	{
		const float Pitch = FMath::FRandRange(EvacTurret::MinImpactPitch, EvacTurret::MaxImpactPitch);
		UEvacAudioSettings::PlayAt(World, Sound, Place, bBody ? 1.f : EvacTurret::WorldImpactVolume, Pitch,
			UEvacAudioSettings::GetNearAttenuation());
	}
}
