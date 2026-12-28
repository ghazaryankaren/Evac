#include "Interaction/EvacDoor.h"

#include "Audio/EvacAudioSettings.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Curves/CurveFloat.h"
#include "Engine/World.h"
#include "Evac.h"
#include "EvacGameState.h"
#include "EvacWorldHelpers.h"
#include "GameFramework/GameStateBase.h"
#include "Interaction/EvacDoorDefinition.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Net/UnrealNetwork.h"

namespace EvacDoor
{
	/** Defaults for a door without a door definition, so that a half-configured door still works. */
	constexpr float DefaultOpenAngle = 100.f;
	constexpr float DefaultOpenTime = 0.4f;

	constexpr float PromptHeight = 100.f;

	/**
	 * If the opening is older than the swing by more than this, s, the player joined later and missed it. Latency and a hitch on
	 * arrival stay well below it.
	 */
	constexpr double LateJoinSlack = 1.0;
}

AEvacDoor::AEvacDoor()
{
	bReplicates = true;
	NetDormancy = DORM_Initial;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Frame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Frame"));
	SetRootComponent(Frame);

	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(Frame);
	Hinge->SetMobility(EComponentMobility::Movable);

	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Leaf->SetupAttachment(Hinge);
	Leaf->SetMobility(EComponentMobility::Movable);

	// Attached to the frame, not the leaf, so that its forward does not turn with the swing.
	Interactable = CreateDefaultSubobject<UEvacInteractableComponent>(TEXT("Interactable"));
	Interactable->SetupAttachment(Frame);
	Interactable->SetRelativeLocation(FVector(0.f, 0.f, EvacDoor::PromptHeight));
	Interactable->SetMarkedAtSpot(true);
}

void AEvacDoor::BeginPlay()
{
	Super::BeginPlay();

	HingeClosedRotation = Hinge->GetRelativeRotation().Quaternion();

	if (!IsValid(GetDoorDefinition()))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s has no door definition: it opens by %.0f degrees in %.1f s."), *GetName(), EvacDoor::DefaultOpenAngle,
			EvacDoor::DefaultOpenTime);
	}

	if (HasAuthority())
	{
		Interactable->OnInteractionCompleted.AddDynamic(this, &AEvacDoor::OnInteractionCompleted);
	}

	// A client that joined after the door was opened received the state before BeginPlay.
	if (IsOpen())
	{
		ApplyOpenState(/*bSeenOpening=*/false);
	}
}

void AEvacDoor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvacDoor, OpenState);
}

void AEvacDoor::OnInteractionCompleted(AEvacSurvivorCharacter* Character)
{
	OpenAwayFrom(Character);
}

void AEvacDoor::OpenAwayFrom(const AActor* Opener)
{
	if (!HasAuthority() || IsOpen() || !IsValid(Opener))
	{
		return;
	}

	FlushNetDormancy();
	// The opener stands on one side, and the door swings to the other.
	OpenState.Side = static_cast<int8>(-Interactable->GetSideOf(Opener->GetActorLocation()));
	OpenState.OpenedAtServerTime = UE::Evac::GetServerTime(GetWorld());
	Interactable->SetInteractionEnabled(false);
	ForceNetUpdate();

	// The listen server's host sees the swing like everyone else.
	ApplyOpenState(/*bSeenOpening=*/true);
	UE_LOG(LogEvac, Log, TEXT("%s opened by %s."), *GetName(), *Opener->GetName());
	AEvacGameState::ReportObjective(this, OpenedEvent);
}

void AEvacDoor::ResetDoor()
{
	if (!HasAuthority())
	{
		return;
	}
	FlushNetDormancy();
	OpenState = FEvacDoorOpenState();
	Interactable->SetInteractionEnabled(true);
	ForceNetUpdate();
	ApplyOpenState(/*bSeenOpening=*/false);
	UE_LOG(LogEvac, Log, TEXT("%s is closed and can be forced again."), *GetName());
}

void AEvacDoor::OnRep_OpenState()
{
	// BeginPlay applies the state itself, because the hinge's closed rotation is not known before it.
	if (!HasActorBegunPlay())
	{
		return;
	}
	const double Age = UE::Evac::GetServerTime(GetWorld()) - OpenState.OpenedAtServerTime;
	const bool bSeenOpening = Age < GetSwingTime() + EvacDoor::LateJoinSlack;
	ApplyOpenState(bSeenOpening);
}

void AEvacDoor::ApplyOpenState(const bool bSeenOpening)
{
	if (!IsOpen())
	{
		SetActorTickEnabled(false);
		SetSwing(0.f);
		return;
	}

	SwingYawSign = GetYawSignForSide(OpenState.Side);
	if (bSeenOpening)
	{
		// Starts on arrival, not at the server time of the opening: the kick that caused it arrived with the same latency, so the
		// door moves when the foot hits it.
		SwingStartTime = GetWorld()->GetTimeSeconds();
		SetActorTickEnabled(true);
		if (const UEvacDoorDefinition* Definition = GetDoorDefinition())
		{
			UEvacAudioSettings::PlayAt(this, Definition->OpenSound, Leaf->GetComponentLocation(), Definition->OpenSoundVolume, 1.f,
				UEvacAudioSettings::GetNearAttenuation());
		}
	}
	else
	{
		SetSwing(1.f);
	}
}

void AEvacDoor::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Time = static_cast<float>(FMath::Clamp((GetWorld()->GetTimeSeconds() - SwingStartTime) / GetSwingTime(), 0.0, 1.0));
	const UEvacDoorDefinition* Definition = GetDoorDefinition();
	const UCurveFloat* Curve = IsValid(Definition) ? Definition->OpenCurve.Get() : nullptr;
	// Without a curve the swing slows down toward the end.
	const float Alpha = IsValid(Curve) ? Curve->GetFloatValue(Time) : 1.f - FMath::Cube(1.f - Time);
	SetSwing(Alpha);

	if (Time >= 1.f)
	{
		SetActorTickEnabled(false);
	}
}

void AEvacDoor::SetSwing(const float Alpha)
{
	const UEvacDoorDefinition* Definition = GetDoorDefinition();
	const float Angle = IsValid(Definition) ? Definition->OpenAngle : EvacDoor::DefaultOpenAngle;
	const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(SwingYawSign * Angle * Alpha));
	Hinge->SetRelativeRotation(HingeClosedRotation * Turn);
}

float AEvacDoor::GetYawSignForSide(const int32 Side) const
{
	// Turn the leaf slightly around the hinge and see which way its center moves. This works no matter which edge the hinge is on
	// and how the meshes are rotated.
	constexpr float TrialAngle = 10.f;
	const FVector Arm = Leaf->Bounds.Origin - Hinge->GetComponentLocation();
	const FVector Moved = FQuat(Hinge->GetUpVector(), FMath::DegreesToRadians(TrialAngle)).RotateVector(Arm);
	const FVector SideDirection = Interactable->GetForwardVector().GetSafeNormal2D() * static_cast<float>(Side);
	return FVector::DotProduct(Moved - Arm, SideDirection) >= 0.f ? 1.f : -1.f;
}

const UEvacDoorDefinition* AEvacDoor::GetDoorDefinition() const
{
	return Cast<UEvacDoorDefinition>(Interactable->GetDefinition());
}

double AEvacDoor::GetSwingTime() const
{
	const UEvacDoorDefinition* Definition = GetDoorDefinition();
	return IsValid(Definition) ? Definition->OpenTime : EvacDoor::DefaultOpenTime;
}
