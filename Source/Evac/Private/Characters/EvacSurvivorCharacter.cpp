#include "Characters/EvacSurvivorCharacter.h"

#include "AbilitySystemComponent.h"
#include "AI/EvacBotController.h"
#include "AI/EvacBotDefinition.h"
#include "Camera/CameraComponent.h"
#include "Camera/EvacCameraBoomComponent.h"
#include "Camera/EvacCameraRigComponent.h"
#include "Camera/EvacPeekComponent.h"
#include "Characters/EvacDownedComponent.h"
#include "Characters/EvacInputDefinition.h"
#include "Characters/EvacPlayerControlsComponent.h"
#include "Combat/EvacAimComponent.h"
#include "Combat/EvacCombatTypes.h"
#include "Combat/EvacGameplayAbility_Aim.h"
#include "Combat/EvacGameplayAbility_Dodge.h"
#include "Combat/EvacGameplayAbility_Grenade.h"
#include "Combat/EvacHealthRegenComponent.h"
#include "Combat/EvacHeldGrenadeComponent.h"
#include "Combat/EvacRagdollComponent.h"
#include "Combat/EvacThrowPreviewComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Evac.h"
#include "EvacGameMode.h"
#include "EvacGameplayTags.h"
#include "EvacPlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/SpringArmComponent.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionComponent.h"
#include "Interaction/EvacInteractionDefinition.h"
#include "Match/EvacReturnComponent.h"
#include "MotionWarpingComponent.h"
#include "Net/UnrealNetwork.h"
#include "Vehicle/EvacGasCan.h"
#include "Vehicle/EvacGasCanDefinition.h"
#include "Vehicle/EvacRiderComponent.h"
#include "World/EvacCharacterSubsystem.h"
#include "World/EvacPushable.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

AEvacSurvivorCharacter::AEvacSurvivorCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// A player possesses the survivor. The game mode changes it for the bot.
	AutoPossessAI = EAutoPossessAI::Disabled;
	AIControllerClass = AEvacBotController::StaticClass();
	// The teammate's HUD shows this survivor at any distance, even inside the helicopter, where the body is hidden.
	bAlwaysRelevant = true;

	InitCamera();
	Peek = CreateDefaultSubobject<UEvacPeekComponent>(TEXT("Peek"));

	Interaction = CreateDefaultSubobject<UEvacInteractionComponent>(TEXT("Interaction"));
	Rider = CreateDefaultSubobject<UEvacRiderComponent>(TEXT("Rider"));
	MotionWarping = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarping"));
	ReviveSpot = CreateDefaultSubobject<UEvacInteractableComponent>(TEXT("ReviveSpot"));
	ReviveSpot->SetupAttachment(RootComponent);
	// Below the middle of the capsule, about where a fallen body lies.
	ReviveSpot->SetRelativeLocation(FVector(0.f, 0.f, -40.f));
	Downed = CreateDefaultSubobject<UEvacDownedComponent>(TEXT("Downed"));

	Controls = CreateDefaultSubobject<UEvacPlayerControlsComponent>(TEXT("Controls"));
	ThrowPreview = CreateDefaultSubobject<UEvacThrowPreviewComponent>(TEXT("ThrowPreview"));
	Aim = CreateDefaultSubobject<UEvacAimComponent>(TEXT("Aim"));
	// The socket comes from the grenade's data when a throw starts.
	HeldGrenade = CreateDefaultSubobject<UEvacHeldGrenadeComponent>(TEXT("HeldGrenade"));
	HeldGrenade->SetupAttachment(GetMesh());
	HealthRegen = CreateDefaultSubobject<UEvacHealthRegenComponent>(TEXT("HealthRegen"));

	AimAbility = UEvacGameplayAbility_Aim::StaticClass();
	DodgeAbility = UEvacGameplayAbility_Dodge::StaticClass();
	GrenadeAbility = UEvacGameplayAbility_Grenade::StaticClass();
}

void AEvacSurvivorCharacter::InitCamera()
{
	CameraBoom = CreateDefaultSubobject<UEvacCameraBoomComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 300.f;
	// The rig moves the start of the boom over the shoulder, so that a wall behind brings the camera to the shoulder instead of
	// into the back.
	CameraBoom->TargetOffset = FVector(0.f, 0.f, GetShoulderHeight());
	CameraBoom->bUsePawnControlRotation = true;
	// NotifyControllerChanged switches it on.
	CameraBoom->bAutoActivate = false;
	CameraBoom->PrimaryComponentTick.bStartWithTickEnabled = false;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	CameraRig = CreateDefaultSubobject<UEvacCameraRigComponent>(TEXT("CameraRig"));
}

TArray<AEvacSurvivorCharacter*> AEvacSurvivorCharacter::FindAll(const UObject* WorldContext)
{
	const UEvacCharacterSubsystem* Characters = UEvacCharacterSubsystem::Get(WorldContext);
	return IsValid(Characters) ? Characters->GetSurvivors() : TArray<AEvacSurvivorCharacter*>();
}

bool AEvacSurvivorCharacter::HasPlayer() const
{
	return IsPlayerControlled() || Rider->IsPlayerDriving();
}

void AEvacSurvivorCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	CameraRig->SetParts(CameraBoom, FollowCamera);
	Downed->SetSpot(ReviveSpot, ReviveInteraction);
}

void AEvacSurvivorCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AEvacSurvivorCharacter, CarriedGasCan);
	DOREPLIFETIME(AEvacSurvivorCharacter, Stats);
	DOREPLIFETIME(AEvacSurvivorCharacter, bBot);
}

void AEvacSurvivorCharacter::BeginPlay()
{
	// Before the components begin play: that is when the ragdoll tells a player who has just joined about a body on the ground.
	GetRagdoll()->OnLaidDown.AddUObject(Downed.Get(), &UEvacDownedComponent::OnBodyLaidDown);

	Super::BeginPlay();

	// Not earlier: the regeneration is an effect on the ability system, which the base class has just set up.
	HealthRegen->Start();
}

void AEvacSurvivorCharacter::UnPossessed()
{
	Super::UnPossessed();

	// Aiming, firing and a held interaction end on a button release that no longer arrives here. A throw takes its direction from the
	// controller.
	FGameplayTagContainer ControllerAbilities;
	ControllerAbilities.AddTag(UE::Evac::GameplayTags::Ability_Interact);
	ControllerAbilities.AddTag(UE::Evac::GameplayTags::Ability_Aim);
	ControllerAbilities.AddTag(UE::Evac::GameplayTags::Ability_Fire);
	ControllerAbilities.AddTag(UE::Evac::GameplayTags::Ability_Grenade);
	GetAbilitySystemComponent()->CancelAbilities(&ControllerAbilities);
}

void AEvacSurvivorCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	// Only the controlling player's machine uses the camera and shows the prompts.
	const bool bPlayedHere = IsValid(GetController()) && GetController()->IsLocalPlayerController();
	UActorComponent* const PlayerParts[] = { CameraBoom, CameraRig, Peek, Interaction };
	for (UActorComponent* Part : PlayerParts)
	{
		Part->SetActive(bPlayedHere);
	}
	Aim->SetComponentTickEnabled(bPlayedHere);
	if (!IsValid(GetController()))
	{
		// The release of the buttons held now will not reach this survivor.
		Controls->ForgetHeldInput();
		Aim->ForgetLean();
	}
}

void AEvacSurvivorCharacter::Restart()
{
	Super::Restart();

	// The engine enables walking for every newly possessed pawn, even one that sits in a vehicle or lies on the ground.
	UpdateMovementMode();
}

void AEvacSurvivorCharacter::OnRep_AttachmentReplication()
{
	Super::OnRep_AttachmentReplication();
	Rider->OnAttachmentChanged();
}

void AEvacSurvivorCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!IsValid(Input))
	{
		UE_LOG(LogEvac, Error, TEXT("%s: Enhanced Input component is missing, input is not bound."), *GetNameSafe(this));
		return;
	}

	ensureMsgf(IsValid(InputDefinition), TEXT("%s: no input definition is set, its buttons do nothing"), *GetName());
	Controls->BindInput(Input);
}

bool AEvacSurvivorCharacter::CanCrouch() const
{
	return Super::CanCrouch() && !IsValid(CarriedGasCan);
}

void AEvacSurvivorCharacter::OnStartCrouch(const float HalfHeightAdjust, const float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	CameraRig->ShiftHeight(ScaledHalfHeightAdjust);
}

void AEvacSurvivorCharacter::OnEndCrouch(const float HalfHeightAdjust, const float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	CameraRig->ShiftHeight(-ScaledHalfHeightAdjust);
}

void AEvacSurvivorCharacter::FellOutOfWorld(const UDamageType& DamageType)
{
	if (!HasAuthority())
	{
		return;
	}
	if (AEvacGameMode* GameMode = GetWorld()->GetAuthGameMode<AEvacGameMode>())
	{
		GameMode->GetReturnComponent()->ReturnFallenSurvivor(this);
		// Otherwise the survivor would keep falling at the new place.
		GetCharacterMovement()->StopMovementImmediately();
	}
}

void AEvacSurvivorCharacter::GrantAbilities()
{
	Super::GrantAbilities();
	GrantAbility(AimAbility, static_cast<int32>(EEvacAbilityInputID::Aim));
	GrantAbility(DodgeAbility, INDEX_NONE);
	GrantAbility(GrenadeAbility, static_cast<int32>(EEvacAbilityInputID::Grenade));
}

void AEvacSurvivorCharacter::ApplyRoleDefinition()
{
	ApplyBotDefinition();
}

void AEvacSurvivorCharacter::InitHealth()
{
	Super::InitHealth();
	if (HasAuthority() && !IsDead())
	{
		HealthRegen->RestartIfRunning();
	}
}

void AEvacSurvivorCharacter::NotifyHurt(const FVector& From)
{
	// If the source is closer than this, the hit came from nobody: the source is the body itself, cm.
	constexpr float LeastSourceDistance = 30.f;
	HealthRegen->Pause();
	// The player's HUD shows where the hit came from.
	const bool bHasSource = FVector::DistSquared(From, GetActorLocation()) > FMath::Square(LeastSourceDistance);
	if (AEvacPlayerController* HurtPlayer = AEvacPlayerController::FindFor(this); IsValid(HurtPlayer) && bHasSource)
	{
		HurtPlayer->TellHit(From);
	}
}

void AEvacSurvivorCharacter::NotifyGoingDown()
{
	Super::NotifyGoingDown();
	Downed->SetGetUpOnRevive(false);
	// Drop the gas can, because the other survivor needs it. The weapons stay with the body.
	if (IsValid(CarriedGasCan))
	{
		CarriedGasCan->Drop();
	}
	GetEquipment()->RememberWeaponInHand();
	Rider->ThrowOut();
}

void AEvacSurvivorCharacter::NotifyDied(AActor* Killer)
{
	Super::NotifyDied(Killer);
	++Stats.Falls;
	if (AEvacGameMode* GameMode = GetWorld()->GetAuthGameMode<AEvacGameMode>())
	{
		GameMode->GetReturnComponent()->OnSurvivorFell();
	}
}

void AEvacSurvivorCharacter::ApplyDeadState()
{
	Downed->UpdateSpot();
	Super::ApplyDeadState();
}

void AEvacSurvivorCharacter::GoDown(UAnimInstance* BodyAnimation, UAnimMontage* DeathMontage)
{
	Downed->CancelGetUp();
	Super::GoDown(BodyAnimation, DeathMontage);
	Downed->UpdateSpot();
}

void AEvacSurvivorCharacter::ComeBack(UAnimInstance* BodyAnimation, UAnimMontage* DeathMontage)
{
	Super::ComeBack(BodyAnimation, DeathMontage);
	Downed->ComeBack();
}

bool AEvacSurvivorCharacter::CanPlayHitMontage() const
{
	// The grenade leaves the hand on schedule no matter what, so nothing may interrupt the throw before that. The grenade in the
	// hand marks this period on every machine.
	return !HeldGrenade->IsVisible();
}

void AEvacSurvivorCharacter::AddGunRoomIgnoredActors(FCollisionQueryParams& Params) const
{
	Params.AddIgnoredActor(CarriedGasCan);
}

void AEvacSurvivorCharacter::NotifyGunRoomRestored()
{
	// If the trigger was held all along, the burst resumes.
	Controls->ResumeHeldFire();
}

void AEvacSurvivorCharacter::GatherCameraHiddenParts(TArray<TWeakObjectPtr<UPrimitiveComponent>>& OutParts) const
{
	OutParts.Add(HeldGrenade);
}

const UEvacAIDefinition* AEvacSurvivorCharacter::GetAIDefinition() const
{
	return BotDefinition;
}

bool AEvacSurvivorCharacter::IsAimingDownSights() const
{
	return Aim->IsAimingDownSights();
}

int32 AEvacSurvivorCharacter::GetLean() const
{
	return Aim->GetLean();
}

float AEvacSurvivorCharacter::GetShotSpread() const
{
	// Only players have the spread that changes with movement and bursts.
	float Degrees = 0.f;
	return Aim->TryGetSpread(Degrees) ? Degrees : Super::GetShotSpread();
}

bool AEvacSurvivorCharacter::IsHeadDown() const
{
	return Aim->IsHeadDown();
}

bool AEvacSurvivorCharacter::IsGettingUp() const
{
	return Downed->IsGettingUp();
}

AActor* AEvacSurvivorCharacter::GetCurrentVehicle() const
{
	return Rider->GetVehicle();
}

bool AEvacSurvivorCharacter::HasFreeHands() const
{
	return Super::HasFreeHands() && !IsValid(CarriedGasCan);
}

const UEvacInputDefinition* AEvacSurvivorCharacter::GetInputDefinition() const
{
	return IsValid(InputDefinition) ? InputDefinition.Get() : GetDefault<UEvacInputDefinition>();
}

void AEvacSurvivorCharacter::SetCrouched(const bool bDown)
{
	if (bDown)
	{
		Crouch();
	}
	else
	{
		UnCrouch();
	}
}

void AEvacSurvivorCharacter::UpdateMovementMode()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	const bool bLies = IsDead() && (GetRagdoll()->IsRagdolling() || GetRagdoll()->IsShowingRestPose());
	if (Rider->IsHeld() || bLies || IsGettingUp())
	{
		Movement->DisableMovement();
	}
	else if (IsDead())
	{
		// Without a ragdoll the body first drops to the ground, see Landed.
		Movement->SetMovementMode(MOVE_Falling);
	}
	else if (Movement->MovementMode == MOVE_None)
	{
		Movement->SetMovementMode(MOVE_Walking);
	}
}

void AEvacSurvivorCharacter::SetAimView(const UEvacWeaponDefinition* AimedWeapon)
{
	CameraRig->SetAimView(AimedWeapon);
}

bool AEvacSurvivorCharacter::IsPeekUseful(int32 Side) const
{
	return Peek->IsUseful(Side);
}

const AEvacPushable* AEvacSurvivorCharacter::GetPushed() const
{
	return Pushed.Get();
}

void AEvacSurvivorCharacter::SetPushed(const AEvacPushable* Thing)
{
	Pushed = Thing;
}

void AEvacSurvivorCharacter::SetLastGrenadeTime(const float Time)
{
	LastGrenadeTime = Time;
	UE_LOG(LogEvac, Verbose, TEXT("Event: OnGrenadeThrown %s"), *GetName());
	OnGrenadeThrown.Broadcast();
}

void AEvacSurvivorCharacter::Revive(float HealthShare /*= 1.f*/, bool bGetUp /*= false*/)
{
	if (!HasAuthority() || !IsDead())
	{
		return;
	}
	UE_LOG(LogEvac, Log, TEXT("%s: back with %.0f%% of its health%s"), *GetName(), 100.f * HealthShare,
		bGetUp ? TEXT(", gets up from the ground") : TEXT(""));
	Downed->SetGetUpOnRevive(bGetUp);
	ReviveWithHealth(HealthShare);
	// A survivor getting up from the ground draws the weapon at the end of the get-up.
	if (!IsGettingUp())
	{
		TakeUpWeapon();
	}
}

void AEvacSurvivorCharacter::TakeUpWeapon()
{
	ApplyBotDefinition();
	GetEquipment()->RestoreWeaponInHand();
}

void AEvacSurvivorCharacter::SetCarriedGasCan(AEvacGasCan* GasCan)
{
	if (HasAuthority() && CarriedGasCan != GasCan)
	{
		CarriedGasCan = GasCan;
		OnRep_CarriedGasCan();
	}
}

void AEvacSurvivorCharacter::OnRep_CarriedGasCan()
{
	UE_LOG(LogEvac, Verbose, TEXT("Event: OnCarriedGasCanChanged %s %s"), *GetName(), *GetNameSafe(CarriedGasCan));
	OnCarriedGasCanChanged.Broadcast();
}

float AEvacSurvivorCharacter::GetCarrySpeedMultiplier() const
{
	const UEvacGasCanDefinition* Definition = IsValid(CarriedGasCan) ? CarriedGasCan->GetDefinition() : nullptr;
	return IsValid(Definition) ? Definition->CarrySpeedMultiplier : 1.f;
}

void AEvacSurvivorCharacter::SetBotDefinition(const UEvacBotDefinition* Definition)
{
	BotDefinition = Definition;
	bBot = IsValid(Definition);
}

void AEvacSurvivorCharacter::ApplyBotDefinition()
{
	if (HasAuthority() && IsValid(BotDefinition))
	{
		GetEquipment()->ArmWith(BotDefinition->Weapon);
	}
}

void AEvacSurvivorCharacter::RecordShot(const bool bHit)
{
	if (HasAuthority())
	{
		++Stats.ShotsFired;
		Aim->NoteShotOnServer();
		Stats.ShotsHit += bHit ? 1 : 0;
	}
}

#if WITH_EDITOR
EDataValidationResult AEvacSurvivorCharacter::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (!IsValid(ReviveInteraction))
	{
		Context.AddError(NSLOCTEXT("EvacSurvivorCharacter", "NoRevive", "Survivor has no revive interaction, nobody could revive them."));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif
