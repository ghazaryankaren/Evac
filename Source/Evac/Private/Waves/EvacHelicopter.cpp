#include "Waves/EvacHelicopter.h"

#include "AI/EvacBotDefinition.h"
#include "Audio/EvacAudioSettings.h"
#include "Camera/CameraComponent.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Evac.h"
#include "EvacGameState.h"
#include "EvacWorldHelpers.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionDefinition.h"
#include "Loading/EvacPreloadSubsystem.h"
#include "NavAreas/NavArea_Null.h"
#include "NavModifierComponent.h"
#include "Vehicle/EvacRiderComponent.h"
#include "World/EvacCharacterSubsystem.h"
#include "World/EvacMissionSubsystem.h"

namespace EvacHelicopter
{
	/** Blend time of the view into the helicopter and back, s. */
	constexpr float ViewBlendTime = 0.6f;

	/** Where a survivor stands after getting out: distance from the door and height of the capsule center above the pad, cm. */
	constexpr float ExitDistance = 100.f;
	constexpr float ExitHeight = 100.f;
}

FVector2D FEvacHelicopterFlight::GetOffset(const float SecondsLeft, const float ApproachSeconds, const float Distance, const float Height)
{
	const float Progress = ApproachSeconds > 0.f ? FMath::Clamp(1.f - SecondsLeft / ApproachSeconds, 0.f, 1.f) : 1.f;
	const float Along = 1.f - FMath::Square(1.f - Progress);
	// Descend only in the second half.
	const float Down = FMath::SmoothStep(0.5f, 1.f, Progress);
	return FVector2D(-Distance * (1.f - Along), Height * (1.f - Down));
}

FVector2D FEvacHelicopterFlight::GetDepartureOffset(const float Seconds, const float ClimbSeconds, const float ClimbHeight,
	const float Acceleration, const float LeanStart)
{
	if (Seconds <= 0.f)
	{
		return FVector2D::ZeroVector;
	}
	const float Climb = ClimbHeight * FMath::SmoothStep(0.f, ClimbSeconds, Seconds);
	// After the climb it keeps rising slowly: this share of the climb height per second.
	constexpr float RiseShare = 0.1f;
	const float StillRising = RiseShare * ClimbHeight * FMath::Max(0.f, Seconds - ClimbSeconds);
	const float Leaning = FMath::Max(0.f, Seconds - LeanStart);
	return FVector2D(0.5f * Acceleration * FMath::Square(Leaning), Climb + StillRising);
}

AEvacHelicopter::AEvacHelicopter()
{
	PrimaryActorTick.bCanEverTick = true;
	// Replicated only for the door and the survivors attached to the seats; each machine computes the flight itself.
	bReplicates = true;
	NetDormancy = DORM_Initial;
	SetReplicateMovement(false);
	bAlwaysRelevant = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	RootComponent = Root;

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	TopRotor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TopRotor"));
	TopRotor->SetupAttachment(Body);
	TopRotor->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	TailRotor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TailRotor"));
	TailRotor->SetupAttachment(Body);
	TailRotor->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Engine = CreateDefaultSubobject<UAudioComponent>(TEXT("Engine"));
	Engine->SetupAttachment(Body);
	Engine->bAutoActivate = false;

	Door = CreateDefaultSubobject<UEvacInteractableComponent>(TEXT("Door"));
	Door->SetupAttachment(Root);
	Door->SetRelativeLocation(FVector(340.f, -125.f, 150.f));
	Door->SetMarkedAtSpot(true);

	SeatA = CreateDefaultSubobject<USceneComponent>(TEXT("SeatA"));
	SeatA->SetupAttachment(Root);
	SeatA->SetRelativeLocation(FVector(340.f, 0.f, 150.f));

	SeatB = CreateDefaultSubobject<USceneComponent>(TEXT("SeatB"));
	SeatB->SetupAttachment(Root);
	SeatB->SetRelativeLocation(FVector(220.f, 0.f, 150.f));

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(Root);
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 300.f));
	CameraBoom->SetUsingAbsoluteRotation(true);
	CameraBoom->TargetArmLength = 2600.f;
	CameraBoom->bDoCollisionTest = false;
	CameraBoom->bEnableCameraLag = true;
	// Keep the camera close: with more lag the helicopter becomes a speck over the empty land beyond the edge of the map.
	CameraBoom->CameraLagSpeed = 2.5f;
	CameraBoom->CameraLagMaxDistance = 2500.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);

	// Keep it out of the navmesh until the body is solid (SetBlocking): a flying helicopter would force a rebuild of the tiles
	// under it every frame. The area comes from the boxes; the failsafe extent for when there are none is tiny.
	NavBlocker = CreateDefaultSubobject<UNavModifierComponent>(TEXT("NavBlocker"));
	NavBlocker->FailsafeExtent = FVector(1.f);
	NavBlocker->AreaClass = UNavArea_Null::StaticClass();
	NavBlocker->SetNavigationRelevancy(false);

	// Shape of the body below 240 cm, in this actor's space.
	Blockers = {
		// The nose and the cabin.
		FBox(FVector(250.f, -86.f, 25.f), FVector(800.f, 86.f, 240.f)),
		// The stub wings with their pods.
		FBox(FVector(50.f, -365.f, 55.f), FVector(250.f, 365.f, 240.f)),
		// The rear of the fuselage.
		FBox(FVector(-250.f, -82.f, 60.f), FVector(50.f, 82.f, 240.f)),
		// The tail boom, at head height.
		FBox(FVector(-750.f, -43.f, 140.f), FVector(-250.f, 43.f, 240.f)),
		// The low fin under the tail.
		FBox(FVector(-700.f, -87.f, 145.f), FVector(-650.f, 87.f, 240.f)),
	};
}

void AEvacHelicopter::SetBlocking(const bool bOn)
{
	if (bBlocking == bOn)
	{
		return;
	}
	bBlocking = bOn;
	for (UBoxComponent* Box : BlockerBoxes)
	{
		if (IsValid(Box))
		{
			Box->SetCollisionEnabled(bOn ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
			Box->SetCanEverAffectNavigation(bOn);
		}
	}
	// Update the bounds first: the modifier keeps the ones it cached while the boxes were off, so the cabin would stay walkable on the
	// navmesh.
	NavBlocker->UpdateNavigationBounds();
	NavBlocker->SetNavigationRelevancy(bOn);
	if (bOn && HasAuthority())
	{
		MoveOutOfBody();
	}
}

void AEvacHelicopter::MoveOutOfBody()
{
	// Clearance from the box in addition to the capsule radius, cm.
	constexpr float ExtraClearance = 10.f;
	const UEvacCharacterSubsystem* Characters = UEvacCharacterSubsystem::Get(this);
	if (!IsValid(Characters))
	{
		return;
	}
	for (AEvacCharacter* Character : Characters->GetAll())
	{
		if (IsValid(Character->GetCurrentVehicle()) || IsValid(Character->GetAttachParentActor()))
		{
			continue;
		}
		const float Radius = Character->GetSimpleCollisionRadius();
		const FVector Inside = GetActorTransform().InverseTransformPosition(Character->GetActorLocation());
		for (const FBox& Local : Blockers)
		{
			const FBox Grown = Local.ExpandBy(FVector(Radius, Radius, Character->GetSimpleCollisionHalfHeight()));
			if (!Grown.IsInsideOrOn(Inside))
			{
				continue;
			}
			FVector Out = Inside;
			const float ToLeft = Inside.Y - Grown.Min.Y;
			const float ToRight = Grown.Max.Y - Inside.Y;
			const float ToBack = Inside.X - Grown.Min.X;
			const float ToFront = Grown.Max.X - Inside.X;
			const float Least = FMath::Min(FMath::Min(ToLeft, ToRight), FMath::Min(ToBack, ToFront));
			if (Least == ToLeft)
			{
				Out.Y = Grown.Min.Y - ExtraClearance;
			}
			else if (Least == ToRight)
			{
				Out.Y = Grown.Max.Y + ExtraClearance;
			}
			else if (Least == ToBack)
			{
				Out.X = Grown.Min.X - ExtraClearance;
			}
			else
			{
				Out.X = Grown.Max.X + ExtraClearance;
			}
			UE_LOG(LogEvac, Log, TEXT("Helicopter down on %s: moved out by %.0f cm"), *Character->GetName(), Least + ExtraClearance);
			const FVector Place = GetActorTransform().TransformPosition(Out);
			Character->TeleportTo(Place, Character->GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/true);
			break;
		}
	}
}

void AEvacHelicopter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UEvacMissionSubsystem* Registry = UEvacMissionSubsystem::Get(this))
	{
		Registry->Unregister(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AEvacHelicopter::BeginPlay()
{
	Super::BeginPlay();
	if (UEvacMissionSubsystem* Registry = UEvacMissionSubsystem::Get(this))
	{
		Registry->Register(this);
	}
	LandingTransform = GetActorTransform();
	if (!IsValid(DoorInteraction))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: no interaction for its door, nobody can get in by it"), *GetName());
	}
	// Audible from afar as it approaches, but not equally loud everywhere.
	if (!IsValid(Engine->AttenuationSettings))
	{
		UEvacPreloadSubsystem::CallWhenLoaded(this, FSimpleDelegate::CreateWeakLambda(this, [this]()
		{
			Engine->AttenuationSettings = UEvacAudioSettings::GetLoudAttenuation();
		}));
	}
	for (const FBox& Local : Blockers)
	{
		UBoxComponent* Box = NewObject<UBoxComponent>(this);
		Box->SetupAttachment(Root);
		Box->SetRelativeLocation(Local.GetCenter());
		Box->SetBoxExtent(Local.GetExtent(), /*bUpdateOverlaps=*/false);
		Box->SetCollisionObjectType(ECC_WorldDynamic);
		Box->SetCollisionResponseToAllChannels(ECR_Block);
		// Otherwise a camera touching the body would jump in toward the character.
		Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Box->bDynamicObstacle = true;
		Box->SetAreaClassOverride(UNavArea_Null::StaticClass());
		Box->SetCanEverAffectNavigation(false);
		Box->RegisterComponent();
		BlockerBoxes.Add(Box);
	}
	TopRotorRest = TopRotor->GetRelativeRotation().Quaternion();
	TailRotorRest = TailRotor->GetRelativeRotation().Quaternion();
	const float CameraYaw = LandingTransform.Rotator().Yaw + DepartureTurn + CameraAngle.Yaw;
	CameraBoom->SetWorldRotation(FRotator(CameraAngle.Pitch, CameraYaw, 0.f));
	SetShown(false);

	// Every machine shows the door's prompt from the same data; the server seats whoever uses it.
	Door->SetDefinition(DoorInteraction);
	if (HasAuthority())
	{
		Occupants.Init(nullptr, 2);
		Door->SetInteractionEnabled(false);
		Door->OnInteractionCompleted.AddDynamic(this, &AEvacHelicopter::OnDoorUsed);
	}
}

void AEvacHelicopter::Spin(UStaticMeshComponent* Rotor, const FQuat& Rest, const FVector& Axis, const float Degrees)
{
	if (!IsValid(Rotor))
	{
		return;
	}
	// Rotate in local space first, then apply the rest rotation: the shaft stays in place however the mesh is tilted.
	const FVector Shaft = Axis.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	Rotor->SetRelativeRotation(Rest * FQuat(Shaft, FMath::DegreesToRadians(Degrees)));
}

void AEvacHelicopter::SetShown(const bool bNewShown)
{
	if (bShown == bNewShown)
	{
		return;
	}
	bShown = bNewShown;
	SetActorHiddenInGame(!bShown);
	if (bShown)
	{
		Engine->Play();
	}
	else
	{
		Engine->Stop();
	}
}

bool AEvacHelicopter::HasFreeSeat() const
{
	return Occupants.Contains(nullptr);
}

void AEvacHelicopter::OnDoorUsed(AEvacSurvivorCharacter* Character)
{
	Board(Character);
}

bool AEvacHelicopter::Board(AEvacSurvivorCharacter* Character)
{
	const AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>();
	if (!HasAuthority()
		|| !IsValid(Character)
		|| Character->IsDead()
		|| Character->IsInVehicle()
		|| !IsValid(GameState)
		|| !GameState->IsHoldFinished()
		|| GameState->IsDeparting())
	{
		return false;
	}
	const int32 Free = Occupants.IndexOfByKey(nullptr);
	if (Free == INDEX_NONE)
	{
		return false;
	}
	Occupants[Free] = Character;
	Character->GetRider()->Enter(this, GetSeat(Free));
	UE::Evac::BlendViewTo(Cast<APlayerController>(Character->GetController()), this, EvacHelicopter::ViewBlendTime);
	UpdateDoor();
	UE_LOG(LogEvac, Log, TEXT("%s got into %s, seat %d"), *Character->GetName(), *GetName(), Free);
	return true;
}

bool AEvacHelicopter::ExitOccupant(AEvacSurvivorCharacter* Character)
{
	const AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>();
	const int32 Seat = Occupants.IndexOfByKey(Character);
	const bool bLeaving = IsValid(GameState) && GameState->IsDeparting();
	if (!HasAuthority() || !IsValid(Character) || Seat == INDEX_NONE || bLeaving)
	{
		return false;
	}
	Occupants[Seat] = nullptr;
	const FVector ExitLocation = GetExitLocation();
	// Out of the door, facing away from the helicopter.
	const FRotator Facing(0.f, (ExitLocation - Door->GetComponentLocation()).GetSafeNormal2D().Rotation().Yaw, 0.f);
	Character->GetRider()->Exit(ExitLocation, Facing);
	UE::Evac::BlendViewTo(Cast<APlayerController>(Character->GetController()), Character, EvacHelicopter::ViewBlendTime);
	UpdateDoor();
	UE_LOG(LogEvac, Log, TEXT("%s got out of %s, seat %d"), *Character->GetName(), *GetName(), Seat);
	return true;
}

bool AEvacHelicopter::LetOut(AEvacSurvivorCharacter* Rider, const FVector* Goal)
{
	return ExitOccupant(Rider);
}

bool AEvacHelicopter::HasSeatFor(const AEvacCharacter* Rider) const
{
	// The door is open only while there is a free seat, see UpdateDoor.
	return Door->IsInteractionEnabled();
}

FVector AEvacHelicopter::GetExitLocation() const
{
	// Exit on the side of the body where the door is.
	const FVector Local = LandingTransform.InverseTransformPosition(Door->GetComponentLocation());
	const FVector Outward = LandingTransform.GetRotation().GetRightVector() * (Local.Y < 0.f ? -1.f : 1.f);
	FVector Location = Door->GetComponentLocation() + Outward * EvacHelicopter::ExitDistance;
	Location.Z = LandingTransform.GetLocation().Z + EvacHelicopter::ExitHeight;
	return Location;
}

void AEvacHelicopter::UpdateDoor()
{
	const AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>();
	const bool bOpen = IsValid(GameState) && GameState->IsHoldFinished() && !GameState->IsDeparting() && HasFreeSeat();
	if (Door->IsInteractionEnabled() != bOpen)
	{
		Door->SetInteractionEnabled(bOpen);
	}
}

void AEvacHelicopter::SeatBotsLeftOutside(const float DeltaSeconds)
{
	const AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>();
	if (!IsValid(GameState) || !GameState->IsHoldFinished() || GameState->IsDeparting())
	{
		BotOutsideSeconds = 0.f;
		return;
	}
	// Check everyone the helicopter waits for: the players and the bots.
	int32 Players = 0;
	bool bPlayerOutside = false;
	TArray<AEvacSurvivorCharacter*> BotsOutside;
	for (AEvacSurvivorCharacter* Survivor : AEvacSurvivorCharacter::FindAll(GetWorld()))
	{
		const bool bInside = Survivor->GetCurrentVehicle() == this;
		if (IsValid(Survivor->GetBotDefinition()))
		{
			if (!bInside && !Survivor->IsDead())
			{
				BotsOutside.Add(Survivor);
			}
		}
		else
		{
			++Players;
			bPlayerOutside |= !bInside;
		}
	}
	if (Players == 0 || bPlayerOutside || BotsOutside.IsEmpty())
	{
		BotOutsideSeconds = 0.f;
		return;
	}
	BotOutsideSeconds += DeltaSeconds;
	if (BotOutsideSeconds < BotBoardGrace)
	{
		return;
	}
	for (AEvacSurvivorCharacter* Bot : BotsOutside)
	{
		const float Distance = FVector::Dist2D(Bot->GetActorLocation(), Door->GetComponentLocation());
		if (Board(Bot))
		{
			UE_LOG(LogEvac, Log, TEXT("Bot %s still outside %.1f s after the players got in, %.0f m from the door: seated"),
				*Bot->GetName(), BotOutsideSeconds, Distance / 100.f);
		}
	}
	BotOutsideSeconds = 0.f;
}

void AEvacHelicopter::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>();
	// Solid only while it stands on the pad. For most of the match it is hidden there and must not block anyone.
	SetBlocking(IsValid(GameState) && GameState->IsHoldFinished() && !GameState->IsDeparting());
	if (HasAuthority())
	{
		UpdateBoarding(DeltaSeconds);
	}
	if (!IsValid(GameState) || (!GameState->IsHoldRunning() && !GameState->IsHoldFinished()))
	{
		SetShown(false);
		return;
	}
	const float SecondsLeft = GameState->IsHoldFinished() ? 0.f : FMath::Max(GameState->GetHoldSecondsLeft(), 0.f);
	if (SecondsLeft > ApproachSeconds)
	{
		SetShown(false);
		return;
	}
	SetShown(true);

	const float Departed = GameState->IsDeparting() ? GameState->GetDepartureSeconds() : -1.f;
	UpdateFlight(SecondsLeft, Departed);
	UpdateEnding(Departed);
	SpinRotors(DeltaSeconds);
}

void AEvacHelicopter::UpdateBoarding(const float DeltaSeconds)
{
	// Free the seats of survivors who have left the game.
	for (TObjectPtr<AEvacSurvivorCharacter>& Occupant : Occupants)
	{
		if (!IsValid(Occupant) || Occupant->GetCurrentVehicle() != this)
		{
			Occupant = nullptr;
		}
	}
	UpdateDoor();
	SeatBotsLeftOutside(DeltaSeconds);
}

void AEvacHelicopter::UpdateFlight(const float SecondsLeft, const float Departed)
{
	const float LandingYaw = LandingTransform.Rotator().Yaw;
	FVector Heading = LandingTransform.GetRotation().GetForwardVector();
	FVector2D Offset = FEvacHelicopterFlight::GetOffset(SecondsLeft, ApproachSeconds, ApproachDistance, ApproachHeight);
	float Pitch = 0.f;
	float Yaw = LandingYaw;
	if (Departed > 0.f)
	{
		// The helicopter turns while climbing and only then leans into the flight, along its final heading. Shares of the climb
		// after which it leans, without a turn and with one, and the time the nose takes to dip, s.
		constexpr float LeanShareStraight = 0.4f;
		constexpr float LeanShareTurning = 0.9f;
		constexpr float DipSeconds = 2.f;
		const float LeanStart = (FMath::IsNearlyZero(DepartureTurn) ? LeanShareStraight : LeanShareTurning) * ClimbSeconds;
		Offset = FEvacHelicopterFlight::GetDepartureOffset(Departed, ClimbSeconds, ClimbHeight, DepartureAcceleration, LeanStart);
		Yaw = LandingYaw + DepartureTurn * FMath::SmoothStep(0.f, ClimbSeconds, Departed);
		Heading = FRotator(0.f, LandingYaw + DepartureTurn, 0.f).Vector();
		Pitch = -DeparturePitch * FMath::SmoothStep(LeanStart, LeanStart + DipSeconds, Departed);
	}
	const FVector Location = LandingTransform.GetLocation() + Heading * Offset.X + FVector::UpVector * Offset.Y;
	SetActorLocationAndRotation(Location, FRotator(Pitch, Yaw, 0.f));
}

void AEvacHelicopter::UpdateEnding(const float Departed)
{
	// When the results open, the camera turns by its own rotation from the Blueprint, so that the helicopter moves on up and to
	// the right, clear of the title and the cards. The rotation is read from the class defaults, because the camera's own
	// rotation is overwritten here. The turn starts this long before the results open and ends this long after, s.
	constexpr float TurnBefore = 0.5f;
	constexpr float TurnAfter = 1.f;
	const AEvacHelicopter* Defaults = GetClass()->GetDefaultObject<AEvacHelicopter>();
	const bool bHasTurn = IsValid(Defaults) && IsValid(Defaults->Camera);
	const FRotator ResultsTurn = bHasTurn ? Defaults->Camera->GetRelativeRotation() : FRotator::ZeroRotator;
	const float TurnAlpha = Departed > 0.f ? FMath::SmoothStep(DepartureSeconds - TurnBefore, DepartureSeconds + TurnAfter, Departed) : 0.f;
	Camera->SetRelativeRotation(ResultsTurn * TurnAlpha);

	// The engine fades with the screen (AEvacHUD::UpdateFinalFade), slightly later, and not to complete silence.
	constexpr float QuietShare = 0.9f;
	constexpr float QuietAfter = 1.5f;
	const float Quiet = FMath::SmoothStep(DepartureSeconds - FadeSeconds, DepartureSeconds + QuietAfter, Departed);
	Engine->SetVolumeMultiplier(Departed > 0.f ? 1.f - QuietShare * Quiet : 1.f);
}

void AEvacHelicopter::SpinRotors(const float DeltaSeconds)
{
	TopRotorDegrees = FMath::Fmod(TopRotorDegrees + TopRotorDegreesPerSecond * DeltaSeconds, 360.f);
	TailRotorDegrees = FMath::Fmod(TailRotorDegrees + TailRotorDegreesPerSecond * DeltaSeconds, 360.f);
	Spin(TopRotor, TopRotorRest, TopRotorAxis, TopRotorDegrees);
	Spin(TailRotor, TailRotorRest, TailRotorAxis, TailRotorDegrees);
}
