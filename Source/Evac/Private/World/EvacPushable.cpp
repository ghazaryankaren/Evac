#include "World/EvacPushable.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Audio/EvacAudioSettings.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Evac.h"
#include "EvacGameState.h"
#include "EvacWorldHelpers.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionComponent.h"
#include "Interaction/EvacInteractionDefinition.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Vehicle/EvacGasCan.h"
#include "Vehicle/EvacVehicle.h"

namespace EvacPushable
{
	/** Lower limits for the length of a path, cm, and of a hold, s, so that nothing divides by zero. */
	constexpr float ShortestWay = 1.f;
	constexpr float ShortestHold = 0.1f;

	/** How long the wheel sound fades out, s: when the object is knocked aside and when it just stops. */
	constexpr float KnockFade = 0.1f;
	constexpr float StopFade = 0.25f;
}

AEvacPushable::AEvacPushable()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	// Often enough for the object to roll smoothly on a client.
	constexpr float UpdatesPerSecond = 30.f;
	SetNetUpdateFrequency(UpdatesPerSecond);

	Start = CreateDefaultSubobject<USceneComponent>(TEXT("Start"));
	SetRootComponent(Start);
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Start);
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Interactable = CreateDefaultSubobject<UEvacInteractableComponent>(TEXT("Interactable"));
	Interactable->SetupAttachment(Body);
	Interactable->SetMarkedAtSpot(true);
}

void AEvacPushable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvacPushable, Share);
	DOREPLIFETIME(AEvacPushable, Pusher);
	DOREPLIFETIME(AEvacPushable, Knock);
}

void AEvacPushable::BeginPlay()
{
	Super::BeginPlay();
	if (!IsValid(Interactable->GetDefinition()))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: its Interactable has no Definition, nobody can push it."), *GetName());
	}
	// Players only, because the bot covers its player in the meantime.
	Interactable->SetUseCondition([](const AEvacSurvivorCharacter* Character)
	{
		return IsValid(Character) && !Character->IsBot() && !IsValid(Character->GetCarriedGasCan());
	});
	// The object does not block its pusher during the hold. Capturing "this" is safe: the functions are stored in a component of this
	// actor and are destroyed with it.
	Interactable->SetHoldTravel([this](AEvacSurvivorCharacter* Character) -> FVector
	{
		LetThrough(Character, true);
		return GetWay() * (1.f - Share);
	}, [this](AEvacSurvivorCharacter* Character) -> void
	{
		LetThrough(Character, false);
	});
	if (HasAuthority())
	{
		Interactable->OnInteractionStarted.AddDynamic(this, &AEvacPushable::OnPushStarted);
		Interactable->OnInteractionCanceled.AddDynamic(this, &AEvacPushable::OnPushStopped);
		Interactable->OnInteractionCompleted.AddDynamic(this, &AEvacPushable::OnPushDone);
	}
	ShownShare = Share;
	PlaceAt(ShownShare);
	if (Knock.bKnocked)
	{
		ApplyKnock();
	}
}

void AEvacPushable::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(RestTimerHandle);
	Super::EndPlay(EndPlayReason);
}

bool AEvacPushable::IsCovering(const FVector& Point) const
{
	if (Knock.bKnocked)
	{
		return false;
	}
	// Margin around the body, cm.
	constexpr float Room = 8.f;
	const FBox Box = Body->CalcLocalBounds().GetBox().ExpandBy(Room);
	const FVector Local = Body->GetComponentTransform().InverseTransformPosition(Point);
	return Local.X > Box.Min.X && Local.X < Box.Max.X && Local.Y > Box.Min.Y && Local.Y < Box.Max.Y;
}

const AEvacVehicle* AEvacPushable::FindRammingVehicle() const
{
	// How far ahead of the body it looks, cm. On contact the vehicle would already be stopped.
	constexpr float Ahead = 60.f;
	const FBoxSphereBounds Bounds = Body->CalcLocalBounds();
	TArray<FOverlapResult> Found;
	const FVector Center = Body->GetComponentTransform().TransformPosition(Bounds.Origin);
	const FCollisionShape Box = FCollisionShape::MakeBox(Bounds.BoxExtent + FVector(Ahead, Ahead, 0.f));
	GetWorld()->OverlapMultiByObjectType(Found, Center, Body->GetComponentQuat(), FCollisionObjectQueryParams(ECC_Vehicle), Box);
	for (const FOverlapResult& Overlap : Found)
	{
		const AEvacVehicle* Vehicle = Cast<AEvacVehicle>(Overlap.GetActor());
		if (!IsValid(Vehicle))
		{
			continue;
		}
		const FVector Velocity = Vehicle->GetVelocity();
		const bool bFastEnough = Velocity.Size() * UE::Evac::CmPerSecondToKmh >= KnockSpeed;
		const bool bTowardIt = ((Body->Bounds.Origin - Vehicle->GetActorLocation()) | Velocity) > 0.f;
		if (bFastEnough && bTowardIt)
		{
			return Vehicle;
		}
	}
	return nullptr;
}

void AEvacPushable::LookForVehicle()
{
	// The launch velocity, cm/s: a little faster than the vehicle, away to the side of it and up.
	constexpr float MaxSpeed = 1100.f;
	constexpr float SpeedShare = 1.15f;
	constexpr float AsideSpeed = 180.f;
	constexpr float UpSpeed = 220.f;
	const AEvacVehicle* Vehicle = FindRammingVehicle();
	if (!IsValid(Vehicle))
	{
		return;
	}
	const FVector Velocity = Vehicle->GetVelocity();
	const FVector FromVehicle = Body->Bounds.Origin - Vehicle->GetActorLocation();
	Knock.Velocity = Velocity.GetClampedToMaxSize2D(MaxSpeed) * SpeedShare + FromVehicle.GetSafeNormal2D() * AsideSpeed
		+ FVector(0.f, 0.f, UpSpeed);
	Knock.bKnocked = true;
	if (IsValid(Pusher))
	{
		// Ends the hold on both machines, see OnPushStopped. Otherwise the pusher would keep walking behind nothing.
		Pusher->GetInteraction()->StopInteract();
	}
	Interactable->SetInteractionEnabled(false);
	ForceNetUpdate();
	ApplyKnock();
	UE_LOG(LogEvac, Log, TEXT("%s was knocked aside by %s at %.0f km/h."), *GetName(), *Vehicle->GetName(),
		Velocity.Size() * UE::Evac::CmPerSecondToKmh);
	AEvacGameState::ReportObjective(this, ClearedEvent);
}

void AEvacPushable::LetOwnVehicleThrough()
{
	const AEvacVehicle* Vehicle = FindRammingVehicle();
	const bool bThrough = IsValid(Vehicle) && Vehicle->IsLocallyControlled();
	Body->SetCollisionResponseToChannel(ECC_Vehicle, bThrough ? ECR_Ignore : ECR_Block);
}

void AEvacPushable::OnRep_Knock()
{
	if (Knock.bKnocked && HasActorBegunPlay())
	{
		ApplyKnock();
	}
}

void AEvacPushable::ApplyKnock()
{
	if (bKnockApplied)
	{
		return;
	}
	bKnockApplied = true;
	if (IsValid(RollAudio))
	{
		RollAudio->FadeOut(EvacPushable::KnockFade, /*FadeVolumeLevel=*/0.f);
		RollAudio = nullptr;
	}
	Body->SetCanEverAffectNavigation(false);
	if (Knock.bRests)
	{
		Body->SetWorldLocationAndRotation(FVector(Knock.RestLocation), Knock.RestRotation);
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return;
	}
	// Cosmetic from here on: it blocks no one, so it does not have to lie the same on every machine.
	Body->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	for (const ECollisionChannel Channel : { ECC_Pawn, ECC_Vehicle, ECC_WorldDynamic, ECC_PhysicsBody, ECC_Camera, ECC_Visibility })
	{
		Body->SetCollisionResponseToChannel(Channel, ECR_Ignore);
	}
	Body->SetMassOverrideInKg(NAME_None, KnockedMass, /*bOverrideMass=*/true);
	Body->SetSimulatePhysics(true);
	Body->SetPhysicsLinearVelocity(FVector(Knock.Velocity));
	// Degrees per second: tumbling over its edge along the flight, plus a slow turn around the vertical axis.
	constexpr float TumbleSpeed = 140.f;
	constexpr float TurnSpeed = 70.f;
	const FVector Edge = FVector::CrossProduct(FVector::UpVector, FVector(Knock.Velocity).GetSafeNormal2D());
	Body->SetPhysicsAngularVelocityInDegrees(Edge * TumbleSpeed + FVector(0.f, 0.f, TurnSpeed));
	constexpr float RestDelay = 6.f;
	GetWorldTimerManager().SetTimer(RestTimerHandle, this, &AEvacPushable::ComeToRest, RestDelay, /*InbLoop=*/false);
}

void AEvacPushable::ComeToRest()
{
	Body->SetSimulatePhysics(false);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (HasAuthority())
	{
		Knock.bRests = true;
		Knock.RestLocation = Body->GetComponentLocation();
		Knock.RestRotation = Body->GetComponentRotation();
	}
}

FVector AEvacPushable::GetWay() const
{
	return -Interactable->GetForwardVector().GetSafeNormal2D() * Distance;
}

bool AEvacPushable::TryGetHands(const UAnimMontage* InPlaying, FEvacPushHands& OutHands) const
{
	if (!IsValid(InPlaying) || !IsValid(Interactable->GetDefinition()) || InPlaying != Interactable->GetDefinition()->HoldMontage)
	{
		return false;
	}
	// The pusher faces against the interactable's forward, so their right hand is on its left.
	const FTransform At = Interactable->GetComponentTransform();
	OutHands.Right = At.TransformPosition(FVector(HandsAt.X, -HandsAt.Y, HandsAt.Z));
	OutHands.Left = At.TransformPosition(HandsAt);
	float Up = 0.f;
	float Ahead = 1.f;
	FMath::SinCos(&Up, &Ahead, FMath::DegreesToRadians(FingersUp));
	OutHands.Fingers = At.TransformVectorNoScale(FVector(-Ahead, 0.f, Up));
	OutHands.Palm = At.TransformVectorNoScale(FVector(-Up, 0.f, -Ahead));
	OutHands.Lean = PusherLean;
	return true;
}

float AEvacPushable::GetShareBeforeClient() const
{
	const UEvacInteractionDefinition* Definition = Interactable->GetDefinition();
	const bool bClientPushes = IsValid(Pusher) && Pusher->IsLocallyControlled() != HasAuthority();
	const UAbilitySystemComponent* Abilities = bClientPushes ? Pusher->GetAbilitySystemComponent() : nullptr;
	if (!IsValid(Abilities)
		|| !IsValid(Definition)
		|| !IsValid(Definition->HoldMontage)
		|| Abilities->GetCurrentMontage() != Definition->HoldMontage)
	{
		return -1.f;
	}
	// The push point where the object was placed. The pusher stands one use distance behind it. Uses the mesh, not the capsule,
	// because the server smooths the body it shows.
	const FVector Way = GetWay();
	const FVector Ahead = Way.GetSafeNormal();
	const FVector Point = Interactable->GetComponentLocation() - Way * ShownShare;
	const FVector Shown = Pusher->GetMesh()->GetComponentLocation();
	const float Pushed = static_cast<float>((Shown - Point) | Ahead) + Definition->UseSpotDistance;
	return FMath::Clamp(Pushed / FMath::Max(EvacPushable::ShortestWay, Distance), 0.f, 1.f);
}

void AEvacPushable::PlaceAt(const float At)
{
	Body->SetWorldLocation(Start->GetComponentLocation() + GetWay() * At);
}

void AEvacPushable::LetThrough(AEvacSurvivorCharacter* Character, const bool bThrough)
{
	if (!IsValid(Character))
	{
		return;
	}
	Character->GetCapsuleComponent()->IgnoreActorWhenMoving(this, bThrough);
	Character->SetPushed(bThrough ? this : nullptr);
	// The object follows the character's movement, and the arms reach for the object. In any other tick order the hands would lag a
	// frame behind it.
	if (bThrough)
	{
		AddTickPrerequisiteComponent(Character->GetCharacterMovement());
		Character->GetMesh()->AddTickPrerequisiteActor(this);
	}
	else
	{
		Character->GetMesh()->RemoveTickPrerequisiteActor(this);
		RemoveTickPrerequisiteComponent(Character->GetCharacterMovement());
	}
}

void AEvacPushable::OnPushStarted(AEvacSurvivorCharacter* Character)
{
	// The object stays solid while the pusher walks around to the handle. BeginHoldTravel lets them through once the hold runs.
	Pusher = Character;
	// Both hands are needed here.
	if (UEvacEquipmentComponent* Equipment = IsValid(Character) ? Character->GetEquipment() : nullptr)
	{
		Equipment->Holster();
	}
}

void AEvacPushable::OnPushStopped(AEvacSurvivorCharacter* Character)
{
	Pusher = nullptr;
	if (Share >= ClearedShare)
	{
		// The way is clear: no more pushing is offered, and the handle no longer takes the button from whatever lay under it.
		Interactable->SetInteractionEnabled(false);
		AEvacGameState::ReportObjective(this, ClearedEvent);
	}
}

void AEvacPushable::OnPushDone(AEvacSurvivorCharacter* Character)
{
	Share = 1.f;
	OnPushStopped(Character);
}

void AEvacPushable::OnRep_Pusher(AEvacSurvivorCharacter* Before)
{
	// The pusher's own machine does both together with the hold, see SetHoldTravel, and may already be pushing again by now. The others
	// only show it.
	if (IsValid(Before) && !Before->IsLocallyControlled())
	{
		LetThrough(Before, false);
	}
	if (IsValid(Pusher) && !Pusher->IsLocallyControlled())
	{
		LetThrough(Pusher, true);
	}
}

void AEvacPushable::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority() && !Knock.bKnocked)
	{
		LookForVehicle();
	}
	if (Knock.bKnocked)
	{
		return;
	}
	if (!HasAuthority())
	{
		LetOwnVehicleThrough();
	}
	AdvancePush(DeltaSeconds);
	const bool bRolls = UpdateShownShare(DeltaSeconds);
	if (GetNetMode() != NM_DedicatedServer)
	{
		UpdateRollSound(bRolls);
	}
}

void AEvacPushable::AdvancePush(const float DeltaSeconds)
{
	// The hold runs only once the pusher stands behind the object, not while they are still walking up to it.
	const UEvacInteractionDefinition* Definition = Interactable->GetDefinition();
	if (HasAuthority() && IsValid(Pusher) && IsValid(Definition) && Interactable->IsHoldRunning())
	{
		Share = FMath::Min(1.f, Share + DeltaSeconds / FMath::Max(EvacPushable::ShortestHold, Definition->HoldDuration));
		Interactable->SetHoldShareDone(Share);
	}
}

bool AEvacPushable::HasRoomFor(const FVector& RollStep) const
{
	// Taken off each side of the body, cm, so that someone who only touches it is not in the way.
	constexpr float Slack = 2.f;
	const FBoxSphereBounds Bounds = Body->CalcLocalBounds();
	const FVector Center = Body->GetComponentTransform().TransformPosition(Bounds.Origin) + RollStep;
	const FCollisionShape Box = FCollisionShape::MakeBox(Bounds.BoxExtent - FVector(Slack));
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacPushableRoom), /*bInTraceComplex=*/false, Pusher);
	FCollisionObjectQueryParams Types(ECC_Pawn);
	Types.AddObjectTypesToQuery(ECC_Vehicle);
	TArray<FOverlapResult> Found;
	GetWorld()->OverlapMultiByObjectType(Found, Center, Body->GetComponentQuat(), Types, Box, Params);
	for (const FOverlapResult& Overlap : Found)
	{
		const AEvacCharacter* Character = Cast<AEvacCharacter>(Overlap.GetActor());
		if (IsValid(Character) && Character->IsDead())
		{
			continue;
		}
		if (!IsValid(Character) || Character->IsPlayerControlled())
		{
			return false;
		}
		FHitResult Hit;
		Character->GetCharacterMovement()->SafeMoveUpdatedComponent(RollStep, Character->GetActorQuat(), /*bSweep=*/true, Hit);
		if (Hit.IsValidBlockingHit())
		{
			return false;
		}
	}
	return true;
}

bool AEvacPushable::UpdateShownShare(const float DeltaSeconds)
{
	const float Before = ShownShare;
	if (const float BeforeClient = GetShareBeforeClient(); BeforeClient >= 0.f)
	{
		// The client walks at once, while the server's share arrives a round trip later. The server in turn updates the client's
		// pose when their moves arrive, not after this actor's tick. If the object followed Share, it would drift away from their
		// hands on either machine.
		constexpr double ClientPushHold = 1.0;
		ShownShare = FMath::Max(ShownShare, BeforeClient);
		ClientPushUntil = GetWorld()->GetTimeSeconds() + ClientPushHold;
	}
	else if (Share >= ShownShare || GetWorld()->GetTimeSeconds() >= ClientPushUntil)
	{
		// A little faster than the push itself, to catch up.
		constexpr float CatchUpRate = 1.3f;
		const UEvacInteractionDefinition* Definition = Interactable->GetDefinition();
		const float HoldDuration = IsValid(Definition) ? Definition->HoldDuration : 1.f;
		const float Speed = CatchUpRate / FMath::Max(EvacPushable::ShortestHold, HoldDuration);
		ShownShare = FMath::FInterpConstantTo(ShownShare, Share, DeltaSeconds, Speed);
	}
	if (ShownShare == Before)
	{
		return false;
	}
	if (HasAuthority() && IsValid(Pusher) && !HasRoomFor(GetWay() * (ShownShare - Before)))
	{
		ShownShare = Before;
		Share = Before;
		// Ends the hold on both machines, see OnPushStopped. The next hold continues from here.
		Pusher->GetInteraction()->StopInteract();
		return false;
	}
	PlaceAt(ShownShare);
	return true;
}

void AEvacPushable::UpdateRollSound(const bool bRolls)
{
	if (!IsValid(RollSound))
	{
		return;
	}
	const bool bHeard = IsValid(RollAudio) && RollAudio->IsPlaying();
	if (bRolls && !bHeard)
	{
		RollAudio = UGameplayStatics::SpawnSoundAttached(RollSound, Body, NAME_None, FVector::ZeroVector,
			EAttachLocation::KeepRelativeOffset, /*bStopWhenAttachedToDestroyed=*/true, /*VolumeMultiplier=*/1.f,
			/*PitchMultiplier=*/1.f, /*StartTime=*/0.f, UEvacAudioSettings::GetNearAttenuation());
	}
	else if (!bRolls && bHeard && !IsValid(Pusher))
	{
		RollAudio->FadeOut(EvacPushable::StopFade, /*FadeVolumeLevel=*/0.f);
		RollAudio = nullptr;
	}
}
