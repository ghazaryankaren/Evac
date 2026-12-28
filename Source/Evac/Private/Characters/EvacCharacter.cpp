#include "Characters/EvacCharacter.h"

#include "AbilitySystemComponent.h"
#include "AI/EvacAIDefinition.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/EvacAnimInstance.h"
#include "Audio/EvacFootstepComponent.h"
#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Characters/EvacSurvivorLook.h"
#include "Combat/EvacCombatTypes.h"
#include "Combat/EvacGameplayAbility_Fire.h"
#include "Combat/EvacGameplayAbility_Melee.h"
#include "Combat/EvacGameplayAbility_Reload.h"
#include "Combat/EvacHealthSet.h"
#include "Combat/EvacHitPhysicsComponent.h"
#include "Combat/EvacRagdollComponent.h"
#include "Combat/EvacShotRules.h"
#include "Combat/EvacShotTrace.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "Evac.h"
#include "EvacGameplayTags.h"
#include "EvacWorldHelpers.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Vehicle/EvacRideable.h"
#include "World/EvacCharacterSubsystem.h"

namespace EvacCharacterBody
{
	/** Size of the standing capsule, cm. */
	constexpr float CapsuleRadius = 42.f;
	constexpr float CapsuleHalfHeight = 96.f;

	/** The bone by which enemies see a character whose body is hidden. */
	const FName HeadBone(TEXT("head"));

	/** Returns where a hit came from: the start of its trace, or the attacker, or a point right in front of the target. */
	FVector FindHitSource(const AEvacCharacter* Target, const FGameplayEffectContextHandle& Context)
	{
		if (!IsValid(Target))
		{
			return FVector::ZeroVector;
		}
		if (const FHitResult* Hit = Context.GetHitResult(); Hit != nullptr && !Hit->TraceStart.IsZero())
		{
			return Hit->TraceStart;
		}
		if (const AActor* Attacker = Context.GetInstigator())
		{
			return Attacker->GetActorLocation();
		}
		return Target->GetActorLocation() + Target->GetActorForwardVector();
	}
}

AEvacCharacter::AEvacCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UEvacMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	GetCapsuleComponent()->InitCapsuleSize(EvacCharacterBody::CapsuleRadius, EvacCharacterBody::CapsuleHalfHeight);
	// Characters do not block cameras, or one walking past would push the camera. A body with the camera inside it is hidden
	// instead, see SetHiddenFromCamera.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	InitMeshes();

	// The controller turns the camera, and the movement component turns the body toward it.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	InitGameplayComponents();
}

void AEvacCharacter::InitMeshes()
{
	// The hidden body has to animate while not rendered, because the visible mesh, the sockets and the server all read its pose.
	USkeletalMeshComponent* Body = GetMesh();
	Body->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -EvacCharacterBody::CapsuleHalfHeight), FRotator(0.f, -90.f, 0.f));
	Body->SetHiddenInGame(true);
	Body->SetCastShadow(false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	// A vehicle's camera would otherwise stop at the driver's body inside the cab.
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	// The visible mesh only shows the body's pose, so it needs neither collision nor overlaps.
	VisibleMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("VisibleMesh"));
	VisibleMesh->SetupAttachment(Body);
	VisibleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisibleMesh->SetGenerateOverlapEvents(false);
	VisibleMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	// The shadow stays when the camera is inside the body and the mesh is hidden from its own player.
	VisibleMesh->bCastHiddenShadow = true;
}

void AEvacCharacter::InitGameplayComponents()
{
	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	AbilitySystem->SetIsReplicated(true);
	AbilitySystem->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	Equipment = CreateDefaultSubobject<UEvacEquipmentComponent>(TEXT("Equipment"));
	Ragdoll = CreateDefaultSubobject<UEvacRagdollComponent>(TEXT("Ragdoll"));
	Footsteps = CreateDefaultSubobject<UEvacFootstepComponent>(TEXT("Footsteps"));
	HitPhysics = CreateDefaultSubobject<UEvacHitPhysicsComponent>(TEXT("HitPhysics"));
	HealthSet = CreateDefaultSubobject<UEvacHealthSet>(TEXT("HealthSet"));

	AttackAbility = UEvacGameplayAbility_Melee::StaticClass();
	FireAbility = UEvacGameplayAbility_Fire::StaticClass();
	ReloadAbility = UEvacGameplayAbility_Reload::StaticClass();
}

UAbilitySystemComponent* AEvacCharacter::GetAbilitySystemComponent() const
{
	return AbilitySystem;
}

UEvacMovementComponent* AEvacCharacter::GetEvacMovement() const
{
	return CastChecked<UEvacMovementComponent>(GetCharacterMovement());
}

void AEvacCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Every machine needs the actor info, for example to play gameplay cues.
	InitAbilitySystem();

	Equipment->OnActiveWeaponChanged.AddUObject(this, &AEvacCharacter::OnActiveWeaponChanged);
	// On a client the weapon may have arrived with the first update, before anyone was listening.
	UpdateLocomotionLayers();

	if (HasAuthority())
	{
		ApplyRoleDefinition();
		InitHealth();
		HealthSet->OnDamaged.AddUObject(this, &AEvacCharacter::OnDamaged);
		HealthSet->OnOutOfHealth.AddUObject(this, &AEvacCharacter::OnOutOfHealth);
	}
	ApplyDeadState();
}

void AEvacCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UEvacCharacterSubsystem* Registry = UEvacCharacterSubsystem::Get(this))
	{
		Registry->Unregister(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AEvacCharacter::InitHealth()
{
	if (!HasAuthority() || bDead)
	{
		return;
	}
	// For a character without a survivor's data.
	constexpr float DefaultMaxHealth = 100.f;
	const float MaxHealth = IsValid(Survivor) ? Survivor->MaxHealth : DefaultMaxHealth;
	AbilitySystem->SetNumericAttributeBase(UEvacHealthSet::GetMaxHealthAttribute(), MaxHealth);
	AbilitySystem->SetNumericAttributeBase(UEvacHealthSet::GetHealthAttribute(), MaxHealth);
}

void AEvacCharacter::OnDamaged(const FGameplayEffectSpec& Spec, const float Damage)
{
	const FGameplayEffectContextHandle Context = Spec.GetContext();
	const FVector From = EvacCharacterBody::FindHitSource(this, Context);
	SetHitReaction(Context, From, Damage);

	// A melee hit interrupts a swing. A bullet or a blast does not.
	if (Spec.GetDynamicAssetTags().HasTagExact(UE::Evac::GameplayTags::Damage_Melee))
	{
		const FGameplayTagContainer MeleeTags(UE::Evac::GameplayTags::Ability_Melee);
		AbilitySystem->CancelAbilities(&MeleeTags);
	}

	NotifyHurt(From);
	ForceNetUpdate();
	PlayHitReaction();
}

void AEvacCharacter::SetHitReaction(const FGameplayEffectContextHandle& Context, const FVector& From, const float Damage)
{
	// Without a hit point the push lands this far above the center of the capsule, cm.
	constexpr float DefaultPointHeight = 40.f;
	// Damage of a rifle bullet, whose push counts as 100 percent.
	constexpr float BulletDamage = 20.f;
	// Limits of the push, as shares of a bullet's: a weak hit still shows, and a strong one does not throw the body around.
	constexpr float WeakestPush = 0.7f;
	constexpr float StrongestPush = 1.8f;
	FVector Direction = From - GetActorLocation();
	Direction.Z = 0.f;
	HitReaction.FromDirection = Direction.GetSafeNormal(UE_SMALL_NUMBER, GetActorForwardVector());
	const FHitResult* Hit = Context.GetHitResult();
	const bool bHasPoint = Hit != nullptr && !Hit->ImpactPoint.IsZero();
	const FVector Point = bHasPoint ? FVector(Hit->ImpactPoint) : GetActorLocation() + FVector(0.f, 0.f, DefaultPointHeight);
	HitReaction.LocalPoint = GetActorTransform().InverseTransformPosition(Point);
	HitReaction.Flight = (Point - From).GetSafeNormal(UE_SMALL_NUMBER, -FVector(HitReaction.FromDirection));
	HitReaction.Push = static_cast<uint8>(FMath::RoundToInt(100.f * FMath::Clamp(Damage / BulletDamage, WeakestPush, StrongestPush)));
	HitReaction.Time = static_cast<float>(UE::Evac::GetServerTime(GetWorld()));
}

void AEvacCharacter::OnOutOfHealth(const FGameplayEffectSpec& Spec)
{
	AActor* Attacker = Spec.GetContext().GetInstigator();
	UE_LOG(LogEvac, Log, TEXT("%s: out of health by %s"), *GetName(), *GetNameSafe(Attacker));
	bDead = true;
	AbilitySystem->CancelAllAbilities();
	NotifyGoingDown();
	Equipment->Holster();
	ApplyDeadState();
	ForceNetUpdate();
	NotifyDied(Attacker);
}

void AEvacCharacter::OnRep_Dead()
{
	ApplyDeadState();
}

void AEvacCharacter::OnRep_HitReaction()
{
	if (HasActorBegunPlay() && WasHitJustNow())
	{
		PlayHitReaction();
	}
}

bool AEvacCharacter::WasHitJustNow() const
{
	constexpr double NewsAge = 1.0;
	return UE::Evac::IsNews(GetWorld(), HitReaction.Time, NewsAge);
}

void AEvacCharacter::ApplyDeadState()
{
	UAnimInstance* BodyAnimation = GetMesh()->GetAnimInstance();
	UAnimMontage* DeathMontage = IsValid(Survivor) ? Survivor->DeathMontage.Get() : nullptr;
	const bool bWasDead = AbilitySystem->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Dead);
	if (bDead == bWasDead)
	{
		return;
	}
	if (bDead)
	{
		GoDown(BodyAnimation, DeathMontage);
	}
	else
	{
		ComeBack(BodyAnimation, DeathMontage);
	}
	UE_LOG(LogEvac, Verbose, TEXT("Event: OnDownChanged %s %d"), *GetName(), bDead ? 1 : 0);
	OnDownChanged.Broadcast();
}

void AEvacCharacter::GoDown(UAnimInstance* BodyAnimation, UAnimMontage* DeathMontage)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	StandUpNow();
	// The springs of a hit reaction must not work against the ragdoll.
	HitPhysics->Stop();
	AbilitySystem->AddLooseGameplayTag(UE::Evac::GameplayTags::State_Dead);
	// The body lies next to its capsule, and no one should walk or drive into something invisible.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);

	const bool bRagdoll = !IsInVehicle() && Ragdoll->StartRagdoll(/*bLayDown=*/ShouldLayDownOnDeath());
	if (bRagdoll)
	{
		// The capsule waits here until the server moves it under the body.
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
		// While this is on, a correction to the owner's client also restores the rotation of the last acknowledged move, which
		// would turn the body away from where the server laid it.
		GetEvacMovement()->SetTurningLocked(true);
		if (GetLocalRole() == ROLE_SimulatedProxy)
		{
			// Smoothing would slide the body to the location that comes with the rest pose.
			SavedSmoothingMode = Movement->NetworkSmoothingMode;
			Movement->NetworkSmoothingMode = ENetworkSmoothingMode::Disabled;
		}
	}
	else if (IsInVehicle())
	{
		Movement->StopMovementImmediately();
	}
	else
	{
		// The body drops to the ground and comes to rest there, see Landed. Stopped in midair it would hang out of reach.
		Movement->Velocity = FVector(0.f, 0.f, FMath::Min(Movement->Velocity.Z, 0.f));
		Movement->SetMovementMode(MOVE_Falling);
	}
	if (!bRagdoll && IsValid(BodyAnimation) && IsValid(DeathMontage))
	{
		BodyAnimation->Montage_Play(DeathMontage);
	}
}

void AEvacCharacter::ReviveWithHealth(const float HealthShare)
{
	bDead = false;
	HealthSet->ResetHealth();
	if (HealthShare < 1.f)
	{
		AbilitySystem->SetNumericAttributeBase(UEvacHealthSet::GetHealthAttribute(),
			FMath::Max(1.f, HealthSet->GetMaxHealth() * FMath::Clamp(HealthShare, 0.f, 1.f)));
	}
	ApplyDeadState();
	ForceNetUpdate();
}

void AEvacCharacter::ComeBack(UAnimInstance* BodyAnimation, UAnimMontage* DeathMontage)
{
	// Blend-out time of the death montage, s.
	constexpr float DeathBlendTime = 0.25f;
	AbilitySystem->RemoveLooseGameplayTag(UE::Evac::GameplayTags::State_Dead);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Block);
	if (SavedSmoothingMode.IsSet())
	{
		GetCharacterMovement()->NetworkSmoothingMode = SavedSmoothingMode.GetValue();
		SavedSmoothingMode.Reset();
	}
	if (IsValid(BodyAnimation) && IsValid(DeathMontage))
	{
		BodyAnimation->Montage_Stop(DeathBlendTime, DeathMontage);
	}
}

void AEvacCharacter::PlayHitReaction()
{
	UAnimInstance* BodyAnimation = GetMesh()->GetAnimInstance();
	if (!IsValid(Survivor) || !IsValid(BodyAnimation) || bDead)
	{
		return;
	}
	// A hit taken just before a dodge may arrive after the dodge has started and must not interrupt it. The montage shows that on
	// every machine, while the ability's tag exists only where the ability runs.
	const UAnimMontage* DodgeMontage = Survivor->DodgeMontage;
	if (IsValid(DodgeMontage) && BodyAnimation->Montage_IsPlaying(DodgeMontage))
	{
		return;
	}
	// Physics pushes the body on top of whatever plays, so the legs keep walking and no montage interrupts a reload.
	if (HitPhysics->CanPlay())
	{
		if (!IsInVehicle() && !IsGettingUp())
		{
			HitPhysics->PlayHit(GetActorTransform().TransformPosition(HitReaction.LocalPoint), FVector(HitReaction.Flight),
				HitReaction.Push / 100.f);
		}
		return;
	}
	if (!CanPlayHitMontage())
	{
		return;
	}
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(FVector(HitReaction.FromDirection));
	UAnimMontage* Montage = nullptr;
	if (FMath::Abs(Local.X) >= FMath::Abs(Local.Y))
	{
		Montage = Local.X >= 0.f ? Survivor->HitReactFront.Get() : Survivor->HitReactBack.Get();
	}
	else
	{
		Montage = Local.Y >= 0.f ? Survivor->HitReactRight.Get() : Survivor->HitReactLeft.Get();
	}
	if (IsValid(Montage))
	{
		BodyAnimation->Montage_Play(Montage);
	}
}

void AEvacCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AEvacCharacter, Survivor);
	DOREPLIFETIME(AEvacCharacter, Team);
	DOREPLIFETIME(AEvacCharacter, bDead);
	DOREPLIFETIME(AEvacCharacter, HitReaction);
	// The owning client and the server have the real acceleration.
	DOREPLIFETIME_CONDITION(AEvacCharacter, PackedAcceleration, COND_SimulatedOnly);
}

void AEvacCharacter::PreReplication(IRepChangedPropertyTracker& ChangedPropertyTracker)
{
	Super::PreReplication(ChangedPropertyTracker);

	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	PackedAcceleration = FEvacPackedAcceleration::Pack(Movement->GetCurrentAcceleration(), Movement->GetMaxAcceleration());
}

void AEvacCharacter::OnRep_PackedAcceleration()
{
	GetEvacMovement()->SetSimulatedAcceleration(PackedAcceleration.Unpack(GetCharacterMovement()->GetMaxAcceleration()));
}

void AEvacCharacter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Editor worlds never call PostInitializeComponents, and a placed character would show nothing there.
	if (!GetWorld()->IsGameWorld())
	{
		ApplySurvivor();
	}
}

void AEvacCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	if (UEvacCharacterSubsystem* Registry = UEvacCharacterSubsystem::Get(this))
	{
		Registry->Register(this);
	}
	ApplySurvivor();
}

FEvacSurvivorLook AEvacCharacter::GetLook() const
{
	FEvacSurvivorLook Look;
	Look.Body = GetMesh();
	Look.VisibleMesh = VisibleMesh;
	Look.Survivor = Survivor;
	return Look;
}

void AEvacCharacter::SetSurvivor(const UEvacSurvivorDefinition* NewSurvivor)
{
	if (!HasAuthority() || NewSurvivor == Survivor)
	{
		return;
	}
	UE_LOG(LogEvac, Verbose, TEXT("%s: becomes %s"), *GetName(), *GetNameSafe(NewSurvivor));
	Survivor = NewSurvivor;

	// During a deferred spawn PostInitializeComponents applies the survivor later.
	if (IsActorInitialized())
	{
		ApplySurvivor();
	}
	if (HasActorBegunPlay())
	{
		InitHealth();
	}
	TellSurvivorChanged();
}

void AEvacCharacter::OnRep_Survivor()
{
	ApplySurvivor();
	TellSurvivorChanged();
}

void AEvacCharacter::TellSurvivorChanged() const
{
	UE_LOG(LogEvac, Verbose, TEXT("Event: OnSurvivorChanged %s %s"), *GetName(), *GetNameSafe(Survivor));
	OnSurvivorChanged.Broadcast();
}

void AEvacCharacter::ApplySurvivor()
{
	USkeletalMeshComponent* Body = GetMesh();

	if (IsValid(LinkedLocomotionLayers))
	{
		Body->UnlinkAnimClassLayers(LinkedLocomotionLayers);
		LinkedLocomotionLayers = nullptr;
	}

	GetLook().Dress();
	if (!IsValid(Survivor))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: no survivor is set, nobody will see it"), *GetName());
		return;
	}

	UpdateLocomotionLayers();

	// The holster points belong to the survivor.
	Equipment->RefreshVisuals();
}

void AEvacCharacter::UpdateLocomotionLayers()
{
	USkeletalMeshComponent* Body = GetMesh();
	const TSubclassOf<UAnimInstance> Unarmed = IsValid(Survivor) ? Survivor->LocomotionLayers : nullptr;
	TSubclassOf<UAnimInstance> Wanted = Unarmed;
	// A weapon without layers of its own keeps the unarmed ones.
	const UEvacWeaponDefinition* InHand = Equipment->GetActiveWeapon();
	if (IsValid(Survivor) && IsValid(InHand))
	{
		if (const TSubclassOf<UAnimInstance> Armed = Survivor->FindArmedLayers(InHand))
		{
			Wanted = Armed;
		}
	}
	if (Wanted == LinkedLocomotionLayers)
	{
		return;
	}
	if (IsValid(LinkedLocomotionLayers))
	{
		Body->UnlinkAnimClassLayers(LinkedLocomotionLayers);
		// A stop animation in progress must not restart in the new layer.
		if (UEvacAnimInstance* BodyAnim = Cast<UEvacAnimInstance>(Body->GetAnimInstance()))
		{
			BodyAnim->NoteLayersRelinked(/*bInUnarmed=*/Wanted == Unarmed);
		}
	}
	LinkedLocomotionLayers = Wanted;
	if (IsValid(Wanted))
	{
		Body->LinkAnimClassLayers(Wanted);
	}
}

void AEvacCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	InitAbilitySystem();
	if (HasAuthority() && !bAbilitiesGranted)
	{
		bAbilitiesGranted = true;
		GrantAbilities();
	}
}

void AEvacCharacter::GrantAbilities()
{
	for (const TSubclassOf<UGameplayAbility>& AbilityClass : DefaultAbilities)
	{
		GrantAbility(AbilityClass, INDEX_NONE);
	}
	// Pressing a bound input activates the ability, and pressing it while the ability runs reaches it as an input event.
	GrantAbility(AttackAbility, static_cast<int32>(EEvacAbilityInputID::Attack));
	GrantAbility(FireAbility, static_cast<int32>(EEvacAbilityInputID::Attack));
	GrantAbility(ReloadAbility, static_cast<int32>(EEvacAbilityInputID::Reload));
}

void AEvacCharacter::GrantAbility(const TSubclassOf<UGameplayAbility>& Ability, const int32 InputID)
{
	constexpr int32 Level = 1;
	if (ensureMsgf(IsValid(Ability), TEXT("%s: one of its abilities is not set"), *GetName()))
	{
		AbilitySystem->GiveAbility(FGameplayAbilitySpec(Ability, Level, InputID, this));
	}
}

void AEvacCharacter::UnPossessed()
{
	Super::UnPossessed();

	InitAbilitySystem();
}

void AEvacCharacter::OnRep_Controller()
{
	Super::OnRep_Controller();

	// On the owning client the controller arrives after the character.
	InitAbilitySystem();
}

void AEvacCharacter::InitAbilitySystem()
{
	AbilitySystem->InitAbilityActorInfo(this, this);
}

bool AEvacCharacter::CanCrouch() const
{
	return Super::CanCrouch() && !bDead && !IsInVehicle() && !IsGettingUp();
}

void AEvacCharacter::StandUpNow()
{
	// Other players' characters on a client follow the crouch that the engine replicates.
	if (bIsCrouched && GetLocalRole() != ROLE_SimulatedProxy)
	{
		GetCharacterMovement()->bWantsToCrouch = false;
		GetCharacterMovement()->UnCrouch(/*bClientSimulation=*/false);
	}
}

float AEvacCharacter::GetShoulderFor(const int32 Lean) const
{
	return Lean == 0 ? ShoulderAside : Lean * (ShoulderAside + LeanReach);
}

FVector AEvacCharacter::GetPeekPoint(const int32 Lean) const
{
	const FRotator Yaw(0.f, GetBaseAimRotation().Yaw, 0.f);
	return GetActorLocation() + FVector(0.f, 0.f, GetShoulderHeight())
		+ Yaw.RotateVector(FVector(0.f, GetShoulderFor(Lean), 0.f));
}

void AEvacCharacter::CancelWeaponAbilities()
{
	FGameplayTagContainer WeaponAbilities;
	WeaponAbilities.AddTag(UE::Evac::GameplayTags::Ability_Melee);
	WeaponAbilities.AddTag(UE::Evac::GameplayTags::Ability_Fire);
	WeaponAbilities.AddTag(UE::Evac::GameplayTags::Ability_Reload);
	WeaponAbilities.AddTag(UE::Evac::GameplayTags::Ability_Aim);
	AbilitySystem->CancelAbilities(&WeaponAbilities);
}

void AEvacCharacter::OnActiveWeaponChanged()
{
	UpdateLocomotionLayers();
	// What the hands were doing belongs to the previous weapon. It ends on every machine that runs it.
	CancelWeaponAbilities();
}

FVector AEvacCharacter::GetShotOrigin() const
{
	return GetPeekPoint(GetLean());
}

void AEvacCharacter::UpdateAimPoint()
{
	// For a closer point the barrel would have to turn across the body, cm.
	constexpr float Nearest = 150.f;
	const UEvacWeaponDefinition* Weapon = Equipment->GetActiveWeapon();
	bHasAimPoint = !bDead && !IsInVehicle() && IsValid(Weapon) && Equipment->IsArmedWith(EEvacWeaponSlot::Firearm);
	if (!bHasAimPoint)
	{
		return;
	}
	// The player's own machine looks through its camera, as the shot does. The others know only the aim direction.
	FVector View = GetShotOrigin();
	FRotator Rotation = GetBaseAimRotation();
	if (const APlayerController* Player = IsLocallyControlled() ? Cast<APlayerController>(Controller) : nullptr)
	{
		Player->GetPlayerViewPoint(View, Rotation);
	}
	const FVector Direction = Rotation.Vector();
	// Start level with the body, so that nothing between the camera and the character counts.
	const FVector Start = View + Direction * FMath::Max(0.f, static_cast<float>(FVector::DotProduct(GetActorLocation() - View, Direction)));
	const FVector End = Start + Direction * Weapon->Range;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacAimPoint), /*bInTraceComplex=*/false, this);
	FHitResult Hit;
	const bool bMet = FEvacShotTrace::FindStop(GetWorld(), Hit, Start, End, FEvacShotTrace::GetShotObjects(), Params);
	const float Distance = bMet ? FMath::Max(Nearest, static_cast<float>(FVector::Dist(Start, Hit.ImpactPoint))) : Weapon->Range;
	AimPoint = Start + Direction * Distance;
}

void AEvacCharacter::UpdateGunRoom()
{
	// A gun that is held up comes down only with this much room to spare, cm, or it would flutter at the edge.
	constexpr float RoomToSpare = 10.f;
	const bool bWasBlocked = bGunBlocked;
	const bool bAims = bHasAimPoint && !IsGettingUp();
	const UEvacWeaponDefinition* Weapon = bAims ? Equipment->GetActiveWeapon() : nullptr;
	bGunBlocked = false;
	if (IsValid(Weapon) && Weapon->MuzzleReach > 0.f)
	{
		// Measured from where the stance puts the shoulder, never from the displayed pose, because the result changes that pose.
		const FRotator View = GetBaseAimRotation();
		const FVector HeldOut = FEvacShotRules::GetHeldOutShoulder(View.Pitch, bIsCrouched, GetLean());
		const FVector Shoulder = GetActorLocation() + FRotator(0.f, View.Yaw, 0.f).RotateVector(HeldOut);
		const FVector Way = (AimPoint - Shoulder).GetSafeNormal();
		const float Reach = Weapon->MuzzleReach + (bWasBlocked ? RoomToSpare : 0.f);
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		Objects.AddObjectTypesToQuery(ECC_Vehicle);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacGunRoom), /*bInTraceComplex=*/false, this);
		AddGunRoomIgnoredActors(Params);
		FHitResult Wall;
		bGunBlocked = !Way.IsNearlyZero()
			&& FEvacShotTrace::FindStop(GetWorld(), Wall, Shoulder, Shoulder + Way * Reach, Objects, Params);
	}
	if (bWasBlocked && !bGunBlocked)
	{
		NotifyGunRoomRestored();
	}
	if (bWasBlocked != bGunBlocked)
	{
		UE_LOG(LogEvac, VeryVerbose, TEXT("Event: OnGunBlockedChanged %s %d"), *GetName(), bGunBlocked ? 1 : 0);
		OnGunBlockedChanged.Broadcast();
	}
}

bool AEvacCharacter::HasAIDefinition() const
{
	return IsValid(GetAIDefinition());
}

float AEvacCharacter::GetShotSpread() const
{
	const UEvacWeaponDefinition* Weapon = Equipment->GetActiveWeapon();
	if (!IsValid(Weapon) || Weapon->Slot != EEvacWeaponSlot::Firearm)
	{
		return 0.f;
	}
	const UEvacAIDefinition* AI = GetAIDefinition();
	const float Error = IsValid(AI) ? AI->AimError : 0.f;
	return FEvacShotRules::GetSpreadDegrees(IsAimingDownSights(), Weapon->HipSpread, Weapon->AimSpread) + Error;
}

void AEvacCharacter::ResetBodyCollision()
{
	const USkeletalMeshComponent* Defaults = GetClass()->GetDefaultObject<AEvacCharacter>()->GetMesh();
	USkeletalMeshComponent* Body = GetMesh();
	Body->SetCollisionObjectType(Defaults->GetCollisionObjectType());
	Body->SetCollisionResponseToChannels(Defaults->GetCollisionResponseToChannels());
	Body->SetCollisionEnabled(Defaults->GetCollisionEnabled());
}

void AEvacCharacter::SetHiddenFromCamera(const bool bHide)
{
	// What a hidden body holds is hidden with it, even if the hands have taken something else since.
	if (bHide == bHiddenFromCamera && !(bHide && Equipment->ConsumeVisualsChanged()))
	{
		return;
	}
	for (const TWeakObjectPtr<UPrimitiveComponent>& Part : HiddenFromCamera)
	{
		if (Part.IsValid())
		{
			Part->SetOwnerNoSee(false);
			Part->SetOnlyOwnerSee(false);
		}
	}
	HiddenFromCamera.Reset();
	bHiddenFromCamera = bHide;
	if (!bHide)
	{
		return;
	}
	HiddenFromCamera.Add(VisibleMesh);
	GatherCameraHiddenParts(HiddenFromCamera);
	Equipment->ForEachVisual([this](UMeshComponent* Visual)
	{
		Visual->bCastHiddenShadow = true;
		HiddenFromCamera.Add(Visual);
	});
	// The player owns only their own body. Any other body is hidden from everyone who does not own it.
	const bool bOwnBody = IsLocallyControlled() && IsPlayerControlled();
	for (const TWeakObjectPtr<UPrimitiveComponent>& Part : HiddenFromCamera)
	{
		Part->SetOwnerNoSee(bOwnBody);
		Part->SetOnlyOwnerSee(!bOwnBody);
	}
}

void AEvacCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (bDead)
	{
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
	}
}

void AEvacCharacter::Tick(const float DeltaSeconds)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AEvacCharacter::Tick);
	Super::Tick(DeltaSeconds);

	UpdateAimPoint();
	UpdateGunRoom();
}

bool AEvacCharacter::IsInVehicle() const
{
	return IsValid(GetCurrentVehicle());
}

bool AEvacCharacter::IsInClosedCabin() const
{
	const AActor* Vehicle = GetCurrentVehicle();
	const IEvacRideable* Ride = IsValid(Vehicle) ? Cast<IEvacRideable>(Vehicle) : nullptr;
	return Ride != nullptr && Ride->HasClosedCabin();
}

void AEvacCharacter::GetSightPoints(TArray<FVector, TInlineAllocator<2>>& OutPoints) const
{
	// Height of a ducked character's only sight point above the center of the lowered capsule, cm. It is below the edge of a
	// waist-high wall some meters away, and as visible as anyone in the open.
	constexpr float DuckedHeight = 10.f;
	if (IsHeadDown())
	{
		OutPoints.Add(GetActorLocation() + FVector(0.f, 0.f, DuckedHeight));
		return;
	}
	// In a vehicle only the head counts, because the seat is inside the cab.
	if (!IsInVehicle())
	{
		OutPoints.Add(GetActorLocation());
	}
	const bool bHasHead = GetMesh()->DoesSocketExist(EvacCharacterBody::HeadBone);
	OutPoints.Add(bHasHead ? GetMesh()->GetSocketLocation(EvacCharacterBody::HeadBone) : GetPawnViewLocation());
}

UAISense_Sight::EVisibilityResult AEvacCharacter::CanBeSeenFrom(const FCanBeSeenFromContext& Context, FVector& OutSeenLocation,
	int32& OutNumberOfLoSChecksPerformed, int32& OutNumberOfAsyncLosCheckRequested, float& OutSightStrength,
	int32* UserData /*= nullptr*/, const FOnPendingVisibilityQueryProcessedDelegate* Delegate /*= nullptr*/)
{
	OutNumberOfLoSChecksPerformed = 0;
	OutNumberOfAsyncLosCheckRequested = 0;
	OutSightStrength = 0.f;
	UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return UAISense_Sight::EVisibilityResult::NotVisible;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacSight), /*bInTraceComplex=*/true, Context.IgnoreActor);
	Params.AddIgnoredActor(this);
	Params.AddIgnoredActor(GetCurrentVehicle());
	TArray<FVector, TInlineAllocator<2>> Points;
	GetSightPoints(Points);
	for (const FVector& Point : Points)
	{
		++OutNumberOfLoSChecksPerformed;
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, Context.ObserverLocation, Point, ECC_Visibility, Params))
		{
			OutSeenLocation = Point;
			OutSightStrength = 1.f;
			return UAISense_Sight::EVisibilityResult::Visible;
		}
	}
	return UAISense_Sight::EVisibilityResult::NotVisible;
}
