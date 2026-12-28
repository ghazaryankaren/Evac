#include "Vehicle/EvacVehicle.h"

#include "Animation/AnimMontage.h"
#include "Audio/EvacAudioSettings.h"
#include "Camera/CameraComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "Evac.h"
#include "EvacGameMode.h"
#include "EvacGameplayTags.h"
#include "EvacGameState.h"
#include "EvacWorldHelpers.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputActionValue.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Match/EvacReturnComponent.h"
#include "NavModifierComponent.h"
#include "Net/UnrealNetwork.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Vehicle/EvacFuelTankComponent.h"
#include "Vehicle/EvacRunOverComponent.h"
#include "Vehicle/EvacTurretComponent.h"
#include "Vehicle/EvacVehicleDefinition.h"
#include "Vehicle/EvacVehicleLockComponent.h"
#include "Vehicle/EvacVehicleMovementComponent.h"
#include "Vehicle/EvacVehicleRecoveryComponent.h"
#include "Vehicle/EvacVehicleSeatsComponent.h"
#include "World/EvacMissionSubsystem.h"

namespace EvacVehicle
{
	/** How fast the body may be pushed out of an overlap, cm/s. The engine's default would send it flying. */
	constexpr float MaxDepenetrationSpeed = 150.f;
}

AEvacVehicle::AEvacVehicle(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UEvacVehicleMovementComponent>(AWheeledVehiclePawn::VehicleMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	// A teammate far behind needs it for the objective marker.
	bAlwaysRelevant = true;

	GetMesh()->SetSimulatePhysics(true);

	// A placed vehicle must not get an AI controller: Chaos would then use its empty input instead of the driver's replicated
	// input.
	AutoPossessAI = EAutoPossessAI::Disabled;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 650.f;
	CameraBoom->SocketOffset = FVector(0.f, 0.f, 120.f);
	// UpdateCamera sets the rotation every frame from whoever looks through this camera on this machine. A passenger does so with
	// their own controller.
	CameraBoom->bUsePawnControlRotation = false;
	CameraBoom->SetUsingAbsoluteRotation(true);
	// The body bounces on its suspension, and a little lag keeps the view steady.
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 10.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	Camera->bUsePawnControlRotation = false;

	DriverSeat = CreateDefaultSubobject<USceneComponent>(TEXT("DriverSeat"));
	DriverSeat->SetupAttachment(RootComponent);

	PassengerSeat = CreateDefaultSubobject<USceneComponent>(TEXT("PassengerSeat"));
	PassengerSeat->SetupAttachment(RootComponent);

	CreateInteractionPoints();

	// Its default area is the null one, where no one can walk.
	NavBlocker = CreateDefaultSubobject<UNavModifierComponent>(TEXT("NavBlocker"));
	FuelTank = CreateDefaultSubobject<UEvacFuelTankComponent>(TEXT("FuelTank"));
	RunOver = CreateDefaultSubobject<UEvacRunOverComponent>(TEXT("RunOver"));
	Lock = CreateDefaultSubobject<UEvacVehicleLockComponent>(TEXT("Lock"));
	Recovery = CreateDefaultSubobject<UEvacVehicleRecoveryComponent>(TEXT("Recovery"));
	Seats = CreateDefaultSubobject<UEvacVehicleSeatsComponent>(TEXT("Seats"));

	CreateTurret();
}

void AEvacVehicle::CreateInteractionPoints()
{
	DriverDoor = CreateDefaultSubobject<UEvacInteractableComponent>(TEXT("DriverDoor"));
	DriverDoor->SetupAttachment(RootComponent);

	PassengerDoor = CreateDefaultSubobject<UEvacInteractableComponent>(TEXT("PassengerDoor"));
	PassengerDoor->SetupAttachment(RootComponent);

	PassengerDriveDoor = CreateDefaultSubobject<UEvacInteractableComponent>(TEXT("PassengerDriveDoor"));
	PassengerDriveDoor->SetupAttachment(RootComponent);

	// Does not move or turn with the tumbling body: the server places it at the middle of the body while the vehicle is tipped.
	FlipSpot = CreateDefaultSubobject<UEvacInteractableComponent>(TEXT("FlipSpot"));
	FlipSpot->SetupAttachment(RootComponent);
	FlipSpot->SetUsingAbsoluteLocation(true);
	FlipSpot->SetUsingAbsoluteRotation(true);

	FuelCap = CreateDefaultSubobject<UEvacInteractableComponent>(TEXT("FuelCap"));
	FuelCap->SetupAttachment(RootComponent);
}

void AEvacVehicle::CreateTurret()
{
	Turret = CreateDefaultSubobject<UEvacTurretComponent>(TEXT("Turret"));
	Turret->SetupAttachment(RootComponent);
	TurretGun = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("TurretGun"));
	TurretPost = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TurretPost"));
	// Visual only: bullets, cameras and paths ignore the gun.
	for (UMeshComponent* Part : { static_cast<UMeshComponent*>(TurretGun.Get()), static_cast<UMeshComponent*>(TurretPost.Get()) })
	{
		Part->SetupAttachment(Turret);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
	}
}

void AEvacVehicle::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Placed where the passenger gets in, with the wording of the driver's door.
	PassengerDriveDoor->SetRelativeTransform(PassengerDoor->GetRelativeTransform());
	PassengerDriveDoor->SetDefinition(DriverDoor->GetDefinition());

	// The mesh is not in navigation, so the modifier uses its fallback box, which is centered on the actor. Each side extends as
	// far as the body does on its longer side.
	const FBox Body = GetMesh()->CalcBounds(FTransform::Identity).GetBox();
	if (Body.IsValid)
	{
		NavBlocker->FailsafeExtent = Body.Max.ComponentMax(-Body.Min);
		NavBlocker->UpdateNavigationBounds();
		NavBlocker->RefreshNavigationModifiers();
	}

	Turret->SetMeshes(TurretGun, TurretPost);
}

UEvacVehicleMovementComponent* AEvacVehicle::GetEvacMovement() const
{
	return Cast<UEvacVehicleMovementComponent>(GetVehicleMovementComponent());
}

void AEvacVehicle::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AEvacVehicle, EngineState);
}

void AEvacVehicle::BeginPlay()
{
	Super::BeginPlay();
	if (UEvacMissionSubsystem* Registry = UEvacMissionSubsystem::Get(this))
	{
		Registry->Register(this);
	}

	if (!IsValid(Definition))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: no vehicle definition, it has no speed limit and lets nobody out"), *GetName());
	}
	if (UEvacVehicleMovementComponent* Movement = GetEvacMovement())
	{
		Movement->SetMaxForwardSpeed(IsValid(Definition) ? Definition->MaxSpeed : 0.f);
		Movement->SetMaxReverseSpeed(IsValid(Definition) ? Definition->MaxReverseSpeed : 0.f);
	}
	// For a placed vehicle, OnConstruction runs in the editor but not again in the game.
	Turret->SetMeshes(TurretGun, TurretPost);
	// A character placed against the vehicle pushes it out of the overlap once their collision is back on. It must move slowly:
	// at the engine's default speed it would fly off.
	if (FBodyInstance* Body = GetMesh()->GetBodyInstance())
	{
		Body->SetMaxDepenetrationVelocity(EvacVehicle::MaxDepenetrationSpeed);
	}
	if (HasAuthority())
	{
		Seats->OnDriverChanged.AddUObject(this, &AEvacVehicle::OnDriverChanged);
		FuelTank->OnFuelChanged.AddUObject(this, &AEvacVehicle::OnFuelChanged);
		// A vehicle that no one has driven yet stands with the brakes on, like one that a driver has left. Chaos starts it
		// unparked, and a bump or a slope would roll it away.
		if (!IsValid(GetDriver()))
		{
			if (UEvacVehicleMovementComponent* Movement = GetEvacMovement())
			{
				Movement->StopForNoDriver();
			}
		}
	}
	ApplyEngineState();
}

void AEvacVehicle::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(EngineStartTimerHandle);
	if (UEvacMissionSubsystem* Registry = UEvacMissionSubsystem::Get(this))
	{
		Registry->Unregister(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AEvacVehicle::OnFuelChanged(const bool bHasFuel)
{
	if (bHasFuel)
	{
		StartEngine();
	}
	else
	{
		SetEngineState(EEvacEngineState::Off);
	}
}

void AEvacVehicle::StartEngine()
{
	if (!HasAuthority() || !FuelTank->IsFueled() || !IsValid(GetDriver()))
	{
		return;
	}
	// A fueled vehicle has a driver: from now on the survivors return to it.
	if (AEvacGameMode* GameMode = GetWorld()->GetAuthGameMode<AEvacGameMode>())
	{
		GameMode->GetReturnComponent()->OnDriveStarted(this, GetDriver());
	}
	AEvacGameState::ReportObjective(this, UE::Evac::GameplayTags::Objective_Driving);
	if (EngineState != EEvacEngineState::Off)
	{
		return;
	}
	SetEngineState(EEvacEngineState::Starting);
	const float StartTime = IsValid(Definition) ? Definition->EngineStartTime : 0.f;
	const FTimerDelegate StartedDelegate = FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (EngineState == EEvacEngineState::Starting)
		{
			SetEngineState(EEvacEngineState::Running);
		}
	});
	GetWorldTimerManager().SetTimer(EngineStartTimerHandle, StartedDelegate, FMath::Max(StartTime, UE_KINDA_SMALL_NUMBER),
		/*InbLoop=*/false);
}

void AEvacVehicle::SetEngineState(const EEvacEngineState NewState)
{
	if (!HasAuthority() || EngineState == NewState)
	{
		return;
	}
	if (NewState == EEvacEngineState::Off)
	{
		GetWorldTimerManager().ClearTimer(EngineStartTimerHandle);
	}
	const bool bStarted = EngineState == EEvacEngineState::Off;
	EngineState = NewState;
	FuelTank->SetSpending(EngineState == EEvacEngineState::Running);
	UE_LOG(LogEvac, Log, TEXT("%s: %s"), *GetName(), *UEnum::GetValueAsString(EngineState));
	ApplyEngineState();
	ForceNetUpdate();
	if (UEvacMissionSubsystem* Mission = UEvacMissionSubsystem::Get(this); IsValid(Mission) && bStarted)
	{
		Mission->OnEngineStarted.Broadcast();
	}
}

void AEvacVehicle::OnRep_EngineState()
{
	ApplyEngineState();
}

void AEvacVehicle::ApplyEngineState()
{
	if (UEvacVehicleMovementComponent* Movement = GetEvacMovement())
	{
		Movement->SetEngineRunning(EngineState == EEvacEngineState::Running);
	}
	if (EngineState != EEvacEngineState::Starting || !IsValid(Definition))
	{
		return;
	}
	if (AEvacSurvivorCharacter* Driver = GetDriver(); IsValid(Driver) && IsValid(Definition->EngineStartMontage))
	{
		Driver->PlayAnimMontage(Definition->EngineStartMontage);
	}
	if (IsValid(Definition->EngineStartSound))
	{
		UGameplayStatics::SpawnSoundAttached(Definition->EngineStartSound, GetMesh(), NAME_None, FVector::ZeroVector,
			EAttachLocation::KeepRelativeOffset, /*bStopWhenAttachedToDestroyed=*/false, /*VolumeMultiplier=*/1.f,
			/*PitchMultiplier=*/1.f, /*StartTime=*/0.f, UEvacAudioSettings::GetNearAttenuation());
	}
}

float AEvacVehicle::GetForwardSpeedKmh() const
{
	const UChaosVehicleMovementComponent* Movement = GetVehicleMovementComponent();
	return IsValid(Movement) ? Movement->GetForwardSpeed() * UE::Evac::CmPerSecondToKmh : 0.f;
}

AEvacSurvivorCharacter* AEvacVehicle::GetDriver() const
{
	return Seats->GetDriver();
}

AEvacSurvivorCharacter* AEvacVehicle::GetPassenger() const
{
	return Seats->GetPassenger();
}

bool AEvacVehicle::BoardAsDriver(AEvacSurvivorCharacter* Character)
{
	return Seats->BoardAsDriver(Character);
}

bool AEvacVehicle::BoardAsPassenger(AEvacSurvivorCharacter* Character)
{
	return Seats->BoardAsPassenger(Character);
}

bool AEvacVehicle::ExitOccupant(AEvacSurvivorCharacter* Character, bool bForced /*= false*/)
{
	return Seats->ExitOccupant(Character, bForced);
}

bool AEvacVehicle::LetOut(AEvacSurvivorCharacter* Rider, const FVector* Goal)
{
	return Goal != nullptr ? Seats->ExitOccupantToward(Rider, *Goal) : ExitOccupant(Rider);
}

bool AEvacVehicle::HasSeatFor(const AEvacCharacter* Rider) const
{
	const AEvacSurvivorCharacter* Passenger = GetPassenger();
	return !IsValid(Passenger) || Passenger == Rider;
}

void AEvacVehicle::OnDriverChanged()
{
	AEvacSurvivorCharacter* Driver = GetDriver();
	APlayerController* PlayerController = IsValid(Driver) ? Cast<APlayerController>(Driver->GetController()) : nullptr;
	if (!IsValid(PlayerController))
	{
		AEvacGameState::WithdrawObjective(this, UE::Evac::GameplayTags::Objective_Driving);
		StopDriving();
		return;
	}
	if (UEvacVehicleMovementComponent* Movement = GetEvacMovement())
	{
		Movement->SetParked(false);
		Movement->SetHandbrakeInput(false);
		Movement->SetBrakeInput(0.f);
	}

	PlayerController->Possess(this);
	// An empty tank does not start, and the driver's prompt says to fill it. The players find out only now, so only now does it
	// become an objective.
	StartEngine();
	if (!FuelTank->IsFueled())
	{
		AEvacGameState::ReportObjective(this, UE::Evac::GameplayTags::Objective_TankFoundEmpty);
	}
	// The driver looks where the vehicle points, not where they looked on foot. The control rotation belongs to the client, so a
	// remote driver is told.
	const FRotator Look(IsValid(Definition) ? Definition->CameraRestPitch : 0.f, GetActorRotation().Yaw, 0.f);
	PlayerController->SetControlRotation(Look);
	if (!PlayerController->IsLocalController())
	{
		PlayerController->ClientSetRotation(Look);
	}
}

void AEvacVehicle::StopDriving()
{
	// The next driver has to turn the key again.
	SetEngineState(EEvacEngineState::Off);
	if (UEvacVehicleMovementComponent* Movement = GetEvacMovement())
	{
		Movement->StopForNoDriver();
	}
}

void AEvacVehicle::UnPossessed()
{
	Super::UnPossessed();

	// Whatever took the controller away, whether an exit or a lost connection, the empty vehicle must not drive on.
	if (HasAuthority())
	{
		StopDriving();
	}
}

void AEvacVehicle::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!IsValid(Input))
	{
		UE_LOG(LogEvac, Error, TEXT("%s: Enhanced Input component is missing, input is not bound."), *GetNameSafe(this));
		return;
	}

	const UInputAction* const Actions[] = { ThrottleAction, BrakeAction, SteerAction, HandbrakeAction, LookAction, ExitAction };
	for (const UInputAction* Action : Actions)
	{
		ensureMsgf(IsValid(Action), TEXT("%s: one of its input actions is not set, its button does nothing"), *GetName());
	}
	// Bind Completed as well: releasing the pedal or the stick must bring the value back to zero.
	Input->BindAction(ThrottleAction, ETriggerEvent::Triggered, this, &AEvacVehicle::OnThrottle);
	Input->BindAction(ThrottleAction, ETriggerEvent::Completed, this, &AEvacVehicle::OnThrottle);
	Input->BindAction(BrakeAction, ETriggerEvent::Triggered, this, &AEvacVehicle::OnBrake);
	Input->BindAction(BrakeAction, ETriggerEvent::Completed, this, &AEvacVehicle::OnBrake);
	Input->BindAction(SteerAction, ETriggerEvent::Triggered, this, &AEvacVehicle::OnSteer);
	Input->BindAction(SteerAction, ETriggerEvent::Completed, this, &AEvacVehicle::OnSteer);
	Input->BindAction(HandbrakeAction, ETriggerEvent::Started, this, &AEvacVehicle::OnHandbrakeStarted);
	Input->BindAction(HandbrakeAction, ETriggerEvent::Completed, this, &AEvacVehicle::OnHandbrakeCompleted);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AEvacVehicle::OnLook);
	Input->BindAction(ExitAction, ETriggerEvent::Started, this, &AEvacVehicle::OnExit);
}

void AEvacVehicle::SetThrottle(const float Value)
{
	if (UChaosVehicleMovementComponent* Movement = GetVehicleMovementComponent())
	{
		Movement->SetThrottleInput(Value);
	}
}

void AEvacVehicle::SetBrake(const float Value)
{
	if (UChaosVehicleMovementComponent* Movement = GetVehicleMovementComponent())
	{
		Movement->SetBrakeInput(Value);
	}
}

void AEvacVehicle::SetSteering(const float Value)
{
	if (UChaosVehicleMovementComponent* Movement = GetVehicleMovementComponent())
	{
		Movement->SetSteeringInput(Value);
	}
}

void AEvacVehicle::SetHandbrake(const bool bOn)
{
	if (UChaosVehicleMovementComponent* Movement = GetVehicleMovementComponent())
	{
		Movement->SetHandbrakeInput(bOn);
	}
}

void AEvacVehicle::OnThrottle(const FInputActionValue& Value)
{
	SetThrottle(Value.Get<float>());
}

void AEvacVehicle::OnBrake(const FInputActionValue& Value)
{
	SetBrake(Value.Get<float>());
}

void AEvacVehicle::OnSteer(const FInputActionValue& Value)
{
	SetSteering(Value.Get<float>());
}

void AEvacVehicle::OnHandbrakeStarted(const FInputActionValue& Value)
{
	SetHandbrake(true);
}

void AEvacVehicle::OnHandbrakeCompleted(const FInputActionValue& Value)
{
	SetHandbrake(false);
}

void AEvacVehicle::OnLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void AEvacVehicle::OnExit(const FInputActionValue& Value)
{
	Seats->ServerRequestExit();
}

void AEvacVehicle::Tick(const float DeltaSeconds)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(AEvacVehicle::Tick);
	Super::Tick(DeltaSeconds);

	UpdateCamera(DeltaSeconds);
}

APlayerController* AEvacVehicle::FindViewer() const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PlayerController = It->Get();
		if (IsValid(PlayerController) && PlayerController->IsLocalController() && PlayerController->GetViewTarget() == this)
		{
			return PlayerController;
		}
	}
	return nullptr;
}

void AEvacVehicle::UpdateCamera(const float DeltaSeconds)
{
	if (!IsValid(Definition))
	{
		return;
	}
	// At most one local player per machine looks through this camera.
	APlayerController* Viewer = FindViewer();
	if (!IsValid(Viewer))
	{
		return;
	}

	// Rotations this close count as the same, degrees.
	constexpr float SameRotation = 0.01f;
	// Interpolation speed of the camera moving to the gunner's offset and back.
	constexpr float OffsetSpeed = 3.f;
	const double Now = GetWorld()->GetTimeSeconds();
	FRotator View = Viewer->GetControlRotation();
	// Any rotation other than the one set here last frame is the player's own look input. Firing the gun also holds the view.
	if (!View.Equals(LastCameraRotation, SameRotation) || Turret->IsTriggerHeldHere())
	{
		LastLookTime = Now;
	}
	if (Now - LastLookTime >= Definition->CameraRecenterDelay)
	{
		const FRotator Behind(Definition->CameraRestPitch, GetActorRotation().Yaw, 0.f);
		View = FMath::RInterpTo(View, Behind, DeltaSeconds, Definition->CameraRecenterSpeed);
		Viewer->SetControlRotation(View);
	}
	LastCameraRotation = View;
	CameraBoom->SetWorldRotation(View);
	const FVector Rest = GetClass()->GetDefaultObject<AEvacVehicle>()->CameraBoom->SocketOffset;
	const FVector Wanted = IsValid(UEvacTurretComponent::FindMannedBy(Viewer)) ? Definition->GunnerCameraOffset : Rest;
	CameraBoom->SocketOffset = FMath::VInterpTo(CameraBoom->SocketOffset, Wanted, DeltaSeconds, OffsetSpeed);
}
