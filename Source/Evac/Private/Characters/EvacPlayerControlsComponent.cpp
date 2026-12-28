#include "Characters/EvacPlayerControlsComponent.h"

#include "Abilities/GameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "Characters/EvacInputDefinition.h"
#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Combat/EvacAimComponent.h"
#include "Combat/EvacCombatTypes.h"
#include "Combat/EvacGameplayAbility_Dodge.h"
#include "Combat/EvacGameplayAbility_Fire.h"
#include "Combat/EvacGrenadeDefinition.h"
#include "Combat/EvacThrowPreviewComponent.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacInventory.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "EvacGameplayTags.h"
#include "GameFramework/Controller.h"
#include "InputActionValue.h"
#include "Interaction/EvacInteractionComponent.h"
#include "TimerManager.h"
#include "UI/Game/EvacHUD.h"

UEvacPlayerControlsComponent::UEvacPlayerControlsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UEvacPlayerControlsComponent::BeginPlay()
{
	Super::BeginPlay();
	// The arc of the grenade starts at the hand, so the survivor has to move first.
	AddTickPrerequisiteActor(GetOwner());
	GetOwningSurvivor()
		->GetAbilitySystemComponent()
		->RegisterGameplayTagEvent(UE::Evac::GameplayTags::State_Throwing)
		.AddUObject(this, &UEvacPlayerControlsComponent::OnThrowingChanged);
}

AEvacSurvivorCharacter* UEvacPlayerControlsComponent::GetOwningSurvivor() const
{
	return CastChecked<AEvacSurvivorCharacter>(GetOwner());
}

void UEvacPlayerControlsComponent::BindInput(UEnhancedInputComponent* Input)
{
	if (!IsValid(Input))
	{
		return;
	}
	const UEvacInputDefinition* Actions = GetOwningSurvivor()->GetInputDefinition();
	BindMove(Input, Actions);
	for (int32 Place = 0; Place < FEvacInventory::NumPlaces; ++Place)
	{
		Input->BindAction(Actions->GetPlaceAction(Place), ETriggerEvent::Started, this, &UEvacPlayerControlsComponent::OnPlacePressed,
			Place);
	}
	BindStance(Input, Actions);
	BindCombat(Input, Actions);
	Input->BindAction(Actions->CycleWeaponAction, ETriggerEvent::Started, this, &UEvacPlayerControlsComponent::OnCycleWeapon);
	Input->BindAction(Actions->DropWeaponAction, ETriggerEvent::Started, this, &UEvacPlayerControlsComponent::OnDropWeapon);
}

void UEvacPlayerControlsComponent::BindMove(UEnhancedInputComponent* Input, const UEvacInputDefinition* Actions)
{
	if (!IsValid(Input) || !IsValid(Actions))
	{
		return;
	}
	Input->BindAction(Actions->MoveAction, ETriggerEvent::Triggered, this, &UEvacPlayerControlsComponent::OnMove);
	Input->BindAction(Actions->MoveAction, ETriggerEvent::Completed, this, &UEvacPlayerControlsComponent::OnMoveReleased);
	Input->BindAction(Actions->LookAction, ETriggerEvent::Triggered, this, &UEvacPlayerControlsComponent::OnLook);
	Input->BindAction(Actions->JumpAction, ETriggerEvent::Started, this, &UEvacPlayerControlsComponent::OnJumpPressed);
	Input->BindAction(Actions->JumpAction, ETriggerEvent::Completed, GetOwningSurvivor(), &ACharacter::StopJumping);
	Input->BindAction(Actions->SprintHoldAction, ETriggerEvent::Started, this, &UEvacPlayerControlsComponent::OnSprintHeld, true);
	Input->BindAction(Actions->SprintHoldAction, ETriggerEvent::Completed, this, &UEvacPlayerControlsComponent::OnSprintHeld, false);
	Input->BindAction(Actions->SprintToggleAction, ETriggerEvent::Started, this, &UEvacPlayerControlsComponent::OnSprintToggled);
	Input->BindAction(Actions->InteractAction, ETriggerEvent::Started, this, &UEvacPlayerControlsComponent::OnInteractPressed);
	Input->BindAction(Actions->InteractAction, ETriggerEvent::Completed, this, &UEvacPlayerControlsComponent::OnInteractReleased);
	Input->BindAction(Actions->InteractAction, ETriggerEvent::Canceled, this, &UEvacPlayerControlsComponent::OnInteractReleased);
}

void UEvacPlayerControlsComponent::BindStance(UEnhancedInputComponent* Input, const UEvacInputDefinition* Actions)
{
	if (!IsValid(Input) || !IsValid(Actions))
	{
		return;
	}
	Input->BindAction(Actions->CrouchAction, ETriggerEvent::Started, this, &UEvacPlayerControlsComponent::OnCrouchPressed);
	for (const int32 Side : { -1, 1 })
	{
		const UInputAction* Lean = Side < 0 ? Actions->LeanLeftAction : Actions->LeanRightAction;
		Input->BindAction(Lean, ETriggerEvent::Started, this, &UEvacPlayerControlsComponent::OnLeanPressed, Side);
		Input->BindAction(Lean, ETriggerEvent::Completed, this, &UEvacPlayerControlsComponent::OnLeanReleased, Side);
		Input->BindAction(Lean, ETriggerEvent::Canceled, this, &UEvacPlayerControlsComponent::OnLeanReleased, Side);
	}
}

void UEvacPlayerControlsComponent::BindCombat(UEnhancedInputComponent* Input, const UEvacInputDefinition* Actions)
{
	if (!IsValid(Input) || !IsValid(Actions))
	{
		return;
	}
	Input->BindAction(Actions->AimAction, ETriggerEvent::Started, this, &UEvacPlayerControlsComponent::OnAimPressed);
	Input->BindAction(Actions->AimAction, ETriggerEvent::Completed, this, &UEvacPlayerControlsComponent::OnAimReleased);
	Input->BindAction(Actions->AimAction, ETriggerEvent::Canceled, this, &UEvacPlayerControlsComponent::OnAimReleased);
	Input->BindAction(Actions->DodgeAction, ETriggerEvent::Started, this, &UEvacPlayerControlsComponent::OnDodgePressed);
	Input->BindAction(Actions->GrenadeAction, ETriggerEvent::Started, this, &UEvacPlayerControlsComponent::OnGrenadePressed);
	Input->BindAction(Actions->GrenadeAction, ETriggerEvent::Completed, this, &UEvacPlayerControlsComponent::OnGrenadeReleased);
	Input->BindAction(Actions->ReloadAction, ETriggerEvent::Started, this, &UEvacPlayerControlsComponent::OnAbilityPressed,
		EEvacAbilityInputID::Reload);
	Input->BindAction(Actions->ReloadAction, ETriggerEvent::Completed, this, &UEvacPlayerControlsComponent::OnAbilityReleased,
		EEvacAbilityInputID::Reload);
	Input->BindAction(Actions->AttackAction, ETriggerEvent::Started, this, &UEvacPlayerControlsComponent::OnAttackPressed);
	Input->BindAction(Actions->AttackAction, ETriggerEvent::Completed, this, &UEvacPlayerControlsComponent::OnAbilityReleased,
		EEvacAbilityInputID::Attack);
	Input->BindAction(Actions->AttackAction, ETriggerEvent::Canceled, this, &UEvacPlayerControlsComponent::OnAbilityReleased,
		EEvacAbilityInputID::Attack);
}

void UEvacPlayerControlsComponent::OnMove(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	UAbilitySystemComponent* Abilities = GetOwningSurvivor()->GetAbilitySystemComponent();
	if (IsValid(Abilities) && Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Attacking))
	{
		// The first event of a swing records where the stick was when the swing began.
		if (!bSwingMoveAxisTaken)
		{
			SwingMoveAxis = LastMoveAxis;
			bSwingMoveAxisTaken = true;
		}
		if (IsNewMoveDuringSwing(Axis))
		{
			// The swing stops at once, even before it hits, and the step below happens in the same frame.
			const FGameplayTagContainer MeleeTags(UE::Evac::GameplayTags::Ability_Melee);
			Abilities->CancelAbilities(&MeleeTags);
		}
	}
	else
	{
		bSwingMoveAxisTaken = false;
	}
	LastMoveAxis = Axis;
	Walk(Axis);
}

bool UEvacPlayerControlsComponent::IsNewMoveDuringSwing(const FVector2D& Axis) const
{
	// A stick pushed less than this counts as released.
	constexpr float StickTolerance = 0.1f;
	// Cosine of the turn that counts as a new push of the stick, about 25 degrees.
	constexpr float TurnCosine = 0.9f;
	if (Axis.IsNearlyZero(StickTolerance))
	{
		return false;
	}
	if (SwingMoveAxis.IsNearlyZero(StickTolerance))
	{
		return true;
	}
	return FVector2D::DotProduct(Axis.GetSafeNormal(), SwingMoveAxis.GetSafeNormal()) < TurnCosine;
}

void UEvacPlayerControlsComponent::Walk(const FVector2D& Axis)
{
	AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	if (!IsValid(Survivor->GetController()) || Axis.IsNearlyZero())
	{
		return;
	}

	// The end of an interaction, a swing and a dodge always play out. A downed survivor does not steer, even while the body is
	// still falling.
	const UAbilitySystemComponent* Abilities = Survivor->GetAbilitySystemComponent();
	if (Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_FinishingInteraction)
		|| Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Attacking)
		|| Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Dodging)
		|| Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Dead))
	{
		return;
	}

	// A held interaction needs the character to stand still.
	Survivor->GetInteraction()->StopInteract();

	const FRotationMatrix YawMatrix(FRotator(0.f, Survivor->GetControlRotation().Yaw, 0.f));
	Survivor->AddMovementInput(YawMatrix.GetUnitAxis(EAxis::X), Axis.Y);
	Survivor->AddMovementInput(YawMatrix.GetUnitAxis(EAxis::Y), Axis.X);
}

void UEvacPlayerControlsComponent::OnMoveReleased()
{
	// A stick released during a swing and pushed again interrupts it, see OnMove.
	LastMoveAxis = FVector2D::ZeroVector;
	SwingMoveAxis = FVector2D::ZeroVector;

	// The gamepad sprint lasts until the character stops.
	if (bSprintToggled)
	{
		bSprintToggled = false;
		UpdateSprintRequest();
	}
}

void UEvacPlayerControlsComponent::OnLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	GetOwningSurvivor()->AddControllerYawInput(Axis.X);
	GetOwningSurvivor()->AddControllerPitchInput(Axis.Y);
}

void UEvacPlayerControlsComponent::OnJumpPressed()
{
	if (IsStanceLocked())
	{
		return;
	}
	AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	if (Survivor->bIsCrouched)
	{
		Survivor->SetCrouched(false);
		return;
	}
	Survivor->Jump();
}

void UEvacPlayerControlsComponent::OnSprintHeld(const bool bHeld)
{
	bSprintHeld = bHeld;
	UpdateSprintRequest();
}

void UEvacPlayerControlsComponent::OnSprintToggled()
{
	bSprintToggled = !bSprintToggled;
	UpdateSprintRequest();
}

void UEvacPlayerControlsComponent::ForgetHeldInput()
{
	StopThrowPreview();
	LastMoveAxis = FVector2D::ZeroVector;
	SwingMoveAxis = FVector2D::ZeroVector;
	bLeanHeld[0] = false;
	bLeanHeld[1] = false;
	bSprintHeld = false;
	bSprintToggled = false;
	UpdateSprintRequest();
	// AbilityLocalInputReleased would call the server from a client, and this survivor no longer has a connection.
	for (FGameplayAbilitySpec& Spec : GetOwningSurvivor()->GetAbilitySystemComponent()->GetActivatableAbilities())
	{
		Spec.InputPressed = false;
	}
}

void UEvacPlayerControlsComponent::UpdateSprintRequest()
{
	AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	const bool bSprint = bSprintHeld || bSprintToggled;
	if (bSprint && Survivor->bIsCrouched)
	{
		Survivor->SetCrouched(false);
	}
	Survivor->GetEvacMovement()->SetSprintRequested(bSprint);
}

void UEvacPlayerControlsComponent::OnCrouchPressed()
{
	if (IsStanceLocked())
	{
		return;
	}
	AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	Survivor->SetCrouched(!Survivor->GetEvacMovement()->bWantsToCrouch);
}

bool UEvacPlayerControlsComponent::IsStanceLocked() const
{
	const UAbilitySystemComponent* Abilities = GetOwningSurvivor()->GetAbilitySystemComponent();
	return Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_FinishingInteraction)
		|| Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Interacting)
		|| Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Attacking)
		|| Abilities->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Dodging);
}

void UEvacPlayerControlsComponent::OnDodgePressed()
{
	// This machine picks the direction, and the event carries it to the server.
	AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	const float ViewYaw = IsValid(Survivor->GetController()) ? Survivor->GetControlRotation().Yaw : Survivor->GetActorRotation().Yaw;
	// Prefer the stick to the last movement input, because during a swing the stick causes no movement. The axes are the same as
	// in Walk.
	FVector Stick = Survivor->GetLastMovementInputVector();
	if (!LastMoveAxis.IsNearlyZero())
	{
		const FRotationMatrix View(FRotator(0.f, ViewYaw, 0.f));
		Stick = View.GetUnitAxis(EAxis::X) * LastMoveAxis.Y + View.GetUnitAxis(EAxis::Y) * LastMoveAxis.X;
	}
	float RollYaw = 0.f;
	if (!UEvacGameplayAbility_Dodge::TryPickYaw(Stick, ViewYaw, Survivor->GetActorRotation().Yaw, RollYaw))
	{
		return;
	}
	if (Survivor->bIsCrouched)
	{
		Survivor->SetCrouched(false);
	}
	const FGameplayEventData Payload = UEvacGameplayAbility_Dodge::MakeEvent(Survivor, RollYaw);
	Survivor->GetAbilitySystemComponent()->HandleGameplayEvent(UE::Evac::GameplayTags::Event_Dodge, &Payload);
}

void UEvacPlayerControlsComponent::OnLeanPressed(const int32 Side)
{
	if (!GetOwningSurvivor()->IsAimingDownSights() || AreClicksIgnored())
	{
		return;
	}
	bLeanHeld[Side < 0 ? 0 : 1] = true;
	GetOwningSurvivor()->GetAim()->SetLean(Side);
}

void UEvacPlayerControlsComponent::OnLeanReleased(const int32 Side)
{
	bLeanHeld[Side < 0 ? 0 : 1] = false;
	int32 SideStillHeld = 0;
	if (bLeanHeld[0])
	{
		SideStillHeld = -1;
	}
	else if (bLeanHeld[1])
	{
		SideStillHeld = 1;
	}
	GetOwningSurvivor()->GetAim()->SetLean(SideStillHeld);
}

void UEvacPlayerControlsComponent::OnInteractPressed()
{
	// While aiming the same key leans out.
	if (GetOwningSurvivor()->IsAimingDownSights() && !GetOwningSurvivor()->IsInVehicle())
	{
		return;
	}
	GetOwningSurvivor()->GetInteraction()->StartInteract();
}

void UEvacPlayerControlsComponent::OnInteractReleased()
{
	GetOwningSurvivor()->GetInteraction()->StopInteract();
}

bool UEvacPlayerControlsComponent::AreClicksIgnored() const
{
	const AEvacHUD* HUD = AEvacHUD::Get(GetOwningSurvivor()->GetController());
	return IsValid(HUD) && HUD->IsPointerModeOn();
}

void UEvacPlayerControlsComponent::OnAttackPressed()
{
	if (!AreClicksIgnored())
	{
		OnAbilityPressed(EEvacAbilityInputID::Attack);
	}
}

void UEvacPlayerControlsComponent::OnAimPressed()
{
	if (!AreClicksIgnored())
	{
		// The aim button cancels a throw whose arc is showing.
		StopThrowPreview();
		OnAbilityPressed(EEvacAbilityInputID::Aim);
	}
}

void UEvacPlayerControlsComponent::OnAimReleased()
{
	bLeanHeld[0] = false;
	bLeanHeld[1] = false;
	GetOwningSurvivor()->GetAim()->SetLean(0);
	OnAbilityReleased(EEvacAbilityInputID::Aim);
}

void UEvacPlayerControlsComponent::OnAbilityPressed(const EEvacAbilityInputID Ability)
{
	GetOwningSurvivor()->GetAbilitySystemComponent()->AbilityLocalInputPressed(static_cast<int32>(Ability));
}

void UEvacPlayerControlsComponent::OnAbilityReleased(const EEvacAbilityInputID Ability)
{
	GetOwningSurvivor()->GetAbilitySystemComponent()->AbilityLocalInputReleased(static_cast<int32>(Ability));
}

void UEvacPlayerControlsComponent::OnThrowingChanged(const FGameplayTag Tag, const int32 NewCount)
{
	if (NewCount == 0)
	{
		// A fall or a seat in a vehicle ends the throw a moment before the survivor counts as fallen or seated.
		GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UEvacPlayerControlsComponent::ResumeHeldFire);
	}
}

void UEvacPlayerControlsComponent::ResumeHeldFire()
{
	const AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	const UEvacWeaponDefinition* InHand = Survivor->GetEquipment()->GetActiveWeapon();
	const bool bLocalPlayer = Survivor->IsLocallyControlled() && Survivor->IsPlayerControlled();
	if (!bLocalPlayer || AreClicksIgnored() || !IsValid(InHand) || !InHand->bAutomatic)
	{
		return;
	}
	UAbilitySystemComponent* Abilities = Survivor->GetAbilitySystemComponent();
	for (const FGameplayAbilitySpec& Spec : Abilities->GetActivatableAbilities())
	{
		// The spec keeps track of the button even while the ability cannot activate.
		const bool bFireAbility = IsValid(Spec.Ability) && Spec.Ability->IsA<UEvacGameplayAbility_Fire>();
		if (bFireAbility && Spec.InputPressed && !Spec.IsActive())
		{
			Abilities->TryActivateAbility(Spec.Handle);
			return;
		}
	}
}

bool UEvacPlayerControlsComponent::CanThrowGrenade() const
{
	UAbilitySystemComponent* Abilities = GetOwningSurvivor()->GetAbilitySystemComponent();
	const FGameplayAbilitySpec* Spec = Abilities->FindAbilitySpecFromInputID(static_cast<int32>(EEvacAbilityInputID::Grenade));
	return Spec != nullptr
		&& IsValid(Spec->Ability)
		&& Spec->Ability->CanActivateAbility(Spec->Handle, Abilities->AbilityActorInfo.Get());
}

void UEvacPlayerControlsComponent::OnGrenadePressed()
{
	if (CanThrowGrenade())
	{
		ThrowHeldSince = GetWorld()->GetTimeSeconds();
		SetComponentTickEnabled(true);
	}
}

void UEvacPlayerControlsComponent::OnGrenadeReleased()
{
	const bool bThrow = ThrowHeldSince >= 0.0;
	StopThrowPreview();
	if (bThrow)
	{
		OnAbilityPressed(EEvacAbilityInputID::Grenade);
		OnAbilityReleased(EEvacAbilityInputID::Grenade);
	}
}

void UEvacPlayerControlsComponent::StopThrowPreview()
{
	ThrowHeldSince = -1.0;
	SetComponentTickEnabled(false);
	GetOwningSurvivor()->GetThrowPreview()->Hide();
}

void UEvacPlayerControlsComponent::TickComponent(const float DeltaTime, const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AEvacSurvivorCharacter* Survivor = GetOwningSurvivor();
	const UEvacGrenadeDefinition* Grenade = IsValid(Survivor->GetSurvivor()) ? Survivor->GetSurvivor()->Grenade.Get() : nullptr;
	if (!IsValid(Grenade) || !IsValid(Survivor->GetController()) || !CanThrowGrenade())
	{
		// The throw is canceled until the button is pressed again.
		StopThrowPreview();
		return;
	}
	// A press shorter than this is a tap, which throws without showing the arc, s.
	constexpr double TapTime = 0.14;
	if (GetWorld()->GetTimeSeconds() - ThrowHeldSince < TapTime)
	{
		return;
	}
	const FRotator Aim = Survivor->GetControlRotation();
	Survivor->GetThrowPreview()->Show(Grenade, FEvacThrowPath::GetStart(Survivor, Grenade, Aim), Grenade->GetLaunchVelocity(Aim));
}

void UEvacPlayerControlsComponent::OnPlacePressed(const int32 Place)
{
	GetOwningSurvivor()->GetEquipment()->RequestPlace(Place);
}

void UEvacPlayerControlsComponent::OnCycleWeapon(const FInputActionValue& Value)
{
	// Turning the wheel toward the player moves on to the next place. Only the place keys and the on-screen buttons can put a
	// weapon away.
	GetOwningSurvivor()->GetEquipment()->RequestNextPlace(Value.Get<float>() > 0.f ? -1 : 1);
}

void UEvacPlayerControlsComponent::OnDropWeapon()
{
	// While aiming the same key leans out.
	if (!GetOwningSurvivor()->IsAimingDownSights())
	{
		GetOwningSurvivor()->GetEquipment()->RequestDropActive();
	}
}
