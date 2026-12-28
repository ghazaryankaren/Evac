#include "Vehicle/EvacGasCan.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/EvacAnimNotify_PourStart.h"
#include "Animation/EvacAnimNotify_PourStop.h"
#include "Audio/EvacAudioSettings.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorLook.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Evac.h"
#include "EvacGameplayTags.h"
#include "EvacGameState.h"
#include "EvacWorldHelpers.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionDefinition.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Vehicle/EvacFuelTankComponent.h"
#include "Vehicle/EvacGasCanDefinition.h"
#include "Vehicle/EvacVehicle.h"

namespace EvacGasCan
{
	constexpr float SoundFadeOutTime = 0.2f;

	/** Above the bottom of the can, cm. */
	constexpr float PromptHeight = 40.f;

	/** To the right of the carrier, clear of the body, cm. */
	constexpr float DropSideOffset = 50.f;

	/** Half the width of the can plus a small margin, cm. */
	constexpr float HalfWidth = 20.f;

	/** The search for the floor under a can starts this far above its bottom and ends this far below, cm. */
	constexpr float FloorSearchLift = 30.f;
	constexpr float FloorSearchDepth = 500.f;

	/** How often the server checks whether the animation that holds an empty can is still playing, s. */
	constexpr float AnimationCheckInterval = 0.1f;

	/**
	 * Lower limits for the hold and the flow of the fuel, s, because other values are divided by them, and for the playback rate
	 * of the sound.
	 */
	constexpr float ShortestHold = 0.1f;
	constexpr float ShortestFlow = 0.01f;
	constexpr float SlowestSound = 0.01f;
}

AEvacGasCan::AEvacGasCan()
{
	bReplicates = true;
	SetReplicatingMovement(true);
	// In the hand the carrier's arms move the can, and on the floor it stands still.
	PrimaryActorTick.bCanEverTick = false;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(GetRootComponent());
	// Traces hit the can, because the prompt checks for that. It does not block feet.
	Mesh->SetCollisionProfileName(TEXT("IgnoreOnlyPawn"));
	// It does not block wheels either: they find the ground with traces on the WorldDynamic channel, and a blocking can would
	// lift a wheel onto itself.
	Mesh->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);

	// Above the can, so that the prompt shows over it.
	Interactable = CreateDefaultSubobject<UEvacInteractableComponent>(TEXT("Interactable"));
	Interactable->SetupAttachment(GetRootComponent());
	Interactable->SetRelativeLocation(FVector(0.f, 0.f, EvacGasCan::PromptHeight));
}

void AEvacGasCan::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvacGasCan, State);
	DOREPLIFETIME(AEvacGasCan, Carrier);
	DOREPLIFETIME(AEvacGasCan, bPutDown);
	DOREPLIFETIME(AEvacGasCan, PourTank);
	DOREPLIFETIME(AEvacGasCan, bPourByArms);
	DOREPLIFETIME(AEvacGasCan, PourStartTime);
	DOREPLIFETIME(AEvacGasCan, PourCap);
	DOREPLIFETIME(AEvacGasCan, PourYaw);
	DOREPLIFETIME(AEvacGasCan, PourHold);
}

void AEvacGasCan::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// Shows the can to the level designer while placing it.
	Mesh->SetSkeletalMeshAsset(IsValid(Definition) ? Definition->Mesh.Get() : nullptr);
	Interactable->SetDefinition(IsValid(Definition) ? Definition->PickupInteraction.Get() : nullptr);
}

void AEvacGasCan::BeginPlay()
{
	Super::BeginPlay();
	if (!IsValid(Definition))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: no gas can definition, nobody sees it or can take it"), *GetName());
	}
	// Set again here, because the cans on the map are Blueprint instances and may be saved with other responses.
	Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	// One can at a time: whoever carries one gets no prompt for another. Checked on every machine.
	Interactable->SetUseCondition([](const AEvacSurvivorCharacter* Character)
	{
		return IsValid(Character) && !IsValid(Character->GetCarriedGasCan());
	});
	if (HasAuthority())
	{
		Interactable->OnInteractionCompleted.AddDynamic(this, &AEvacGasCan::OnPickedUp);
	}
	ApplyState();
}

void AEvacGasCan::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(PouredOutTimerHandle);
	Super::EndPlay(EndPlayReason);
}

float AEvacGasCan::GetPourTime() const
{
	return static_cast<float>(UE::Evac::GetServerTime(GetWorld()) - PourStartTime);
}

bool AEvacGasCan::TryGetPourPose(float& OutCanUp, FTransform& OutHand, float& OutLeftHand, FVector& OutLeftHandLocation) const
{
	if (State != EEvacGasCanState::Pouring || !IsValid(Definition))
	{
		return false;
	}
	float LeftAtCap = 0.f;
	Definition->GetPourWeights(GetPourTime(), PourHold, OutCanUp, OutLeftHand, LeftAtCap);
	OutHand = Definition->GetPourHand(PourCap, PourYaw);
	const FVector OnCan = Definition->GetPourLeftHandOnCan(PourCap, PourYaw);
	const FVector AtCap = Definition->GetPourLeftHandAtCap(PourCap, PourYaw);
	OutLeftHandLocation = FMath::Lerp(OnCan, AtCap, LeftAtCap);
	return true;
}

void AEvacGasCan::OnPickedUp(AEvacSurvivorCharacter* Character)
{
	if (State != EEvacGasCanState::OnGround || !IsValid(Character) || IsValid(Character->GetCarriedGasCan()))
	{
		return;
	}
	UE_LOG(LogEvac, Log, TEXT("%s: taken by %s"), *GetName(), *Character->GetName());
	Carrier = Character;
	State = EEvacGasCanState::Carried;
	// The can takes up the hand, so the weapon is holstered.
	Character->GetEquipment()->Holster();
	Character->SetCarriedGasCan(this);
	Interactable->SetInteractionEnabled(false);
	AttachToCarrier();
	ApplyState();
	ForceNetUpdate();
	AEvacGameState::ReportObjective(this, UE::Evac::GameplayTags::Objective_GasCanTaken);
}

void AEvacGasCan::AttachToCarrier()
{
	if (!IsValid(Carrier) || !IsValid(Definition))
	{
		return;
	}
	Carrier->GetLook().AttachToHand(GetRootComponent(), Definition->HandBone, Definition->HandOffset);
}

void AEvacGasCan::StartPouring(AEvacVehicle* Tank, const FVector& Cap, const float FacingYaw, const float Hold, const bool bByArms)
{
	if (!HasAuthority() || State != EEvacGasCanState::Carried)
	{
		return;
	}
	PourTank = Tank;
	bPourByArms = bByArms;
	PourStartTime = UE::Evac::GetServerTime(GetWorld());
	PourCap = Cap;
	PourYaw = FacingYaw;
	PourHold = FMath::Max(Hold, EvacGasCan::ShortestHold);
	State = EEvacGasCanState::Pouring;
	bPutDown = false;
	UE_LOG(LogEvac, Log, TEXT("%s: %s begins to pour it into %s for %.1f s"), *GetName(), *GetNameSafe(Carrier),
		*GetNameSafe(Tank), PourHold);
	ApplyState();
	ForceNetUpdate();
}

void AEvacGasCan::NoteFlowStarted()
{
	const UEvacInteractionDefinition* Cap = IsValid(PourTank) ? PourTank->GetFuelTank()->GetCapDefinition() : nullptr;
	if (State != EEvacGasCanState::Pouring || !IsValid(Cap))
	{
		return;
	}
	FlowOfPour = PourStartTime;
	FlowStartTime = GetWorld()->GetTimeSeconds();
	const float StartsAt = Cap->GetNotifyTime(UEvacAnimNotify_PourStart::StaticClass());
	const float StopsAt = Cap->GetNotifyTime(UEvacAnimNotify_PourStop::StaticClass());
	FlowSeconds = FMath::Max(StopsAt - StartsAt, EvacGasCan::ShortestFlow);
	bFlowStopped = false;
	PourTank->GetFuelTank()->NotePouring(this);
}

void AEvacGasCan::NoteFlowStopped()
{
	bFlowStopped = true;
}

float AEvacGasCan::GetFlowShare() const
{
	if (State != EEvacGasCanState::Pouring)
	{
		return 0.f;
	}
	if (bPourByArms)
	{
		// With no animation to ask, the pour time decides, the same way it moves the arms, see TryGetPourPose.
		return IsValid(Definition) ? Definition->GetPouredShare(GetPourTime(), PourHold) : 0.f;
	}
	// The flow of an earlier pour, interrupted and started again, does not count.
	if (FlowOfPour != PourStartTime)
	{
		return 0.f;
	}
	if (bFlowStopped)
	{
		return 1.f;
	}
	// After an early end, the animation stops on this machine before the server's state arrives.
	if (!IsPouredByAnimation())
	{
		return 0.f;
	}
	const float Elapsed = static_cast<float>(GetWorld()->GetTimeSeconds() - FlowStartTime);
	return FMath::Clamp(Elapsed / FlowSeconds, 0.f, 1.f);
}

void AEvacGasCan::PutDownWhilePouring()
{
	if (!HasAuthority() || State != EEvacGasCanState::Pouring || bPutDown || !IsValid(Definition))
	{
		return;
	}
	if (bPouredOut)
	{
		EndPouring();
		return;
	}
	PutDownUnderHand();
	bPutDown = true;
	ApplyState();
	ForceNetUpdate();
}

bool AEvacGasCan::IsPouredByAnimation() const
{
	// Any montage of the ability system. The body's animation uses the same check to leave the arms alone.
	const UAbilitySystemComponent* Abilities = IsValid(Carrier) ? Carrier->GetAbilitySystemComponent() : nullptr;
	return IsValid(Abilities) && IsValid(Abilities->GetCurrentMontage());
}

void AEvacGasCan::PutDownUnderHand()
{
	// The bottom of the can is its bone, which in the hand sits at the mesh's CarriedBone. Search only the static world, because
	// a wheel or the side of the vehicle must not hold the can up.
	const FVector Bottom = Mesh->GetComponentTransform().TransformPosition(Definition->CarriedBone.GetLocation());
	const float Yaw = IsValid(Carrier) ? Carrier->GetActorRotation().Yaw : GetActorRotation().Yaw;
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	FVector Floor = Bottom;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacGasCanPutDown), /*bInTraceComplex=*/false, this);
	const FVector From = Bottom + FVector(0.f, 0.f, EvacGasCan::FloorSearchLift);
	const FVector To = Bottom - FVector(0.f, 0.f, EvacGasCan::FloorSearchDepth);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByObjectType(Hit, From, To, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		Floor = Hit.ImpactPoint;
	}
	SetActorLocationAndRotation(Floor, FRotator(0.f, Yaw, 0.f), /*bSweep=*/false, /*OutSweepHitResult=*/nullptr,
		ETeleportType::TeleportPhysics);
}

void AEvacGasCan::CancelPouring()
{
	if (!HasAuthority() || State != EEvacGasCanState::Pouring || bPouredOut)
	{
		return;
	}
	// The arms lower the can, because the pour weights fall to zero with the state. A can that was already let go returns to the
	// hand.
	UE_LOG(LogEvac, Log, TEXT("%s: %s lets go before the tank is full"), *GetName(), *GetNameSafe(Carrier));
	State = EEvacGasCanState::Carried;
	if (bPutDown)
	{
		bPutDown = false;
		AttachToCarrier();
	}
	ApplyState();
	ForceNetUpdate();
}

void AEvacGasCan::FinishPouring()
{
	if (!HasAuthority() || State != EEvacGasCanState::Pouring || bPouredOut)
	{
		return;
	}
	if (!bPutDown && IsPouredByAnimation())
	{
		// All the fuel is out. The animation goes on and puts the can down at its own notify.
		bPouredOut = true;
		GetWorldTimerManager().SetTimer(PouredOutTimerHandle, this, &AEvacGasCan::EndPouringWithoutAnimation,
			EvacGasCan::AnimationCheckInterval, /*InbLoop=*/true);
		return;
	}
	EndPouring();
}

void AEvacGasCan::EndPouringWithoutAnimation()
{
	if (!IsPouredByAnimation())
	{
		EndPouring();
	}
}

void AEvacGasCan::EndPouring()
{
	UE_LOG(LogEvac, Log, TEXT("%s: empty, put down by %s"), *GetName(), *GetNameSafe(Carrier));
	GetWorldTimerManager().ClearTimer(PouredOutTimerHandle);
	// A can that the hand has let go of stays where it stands. Otherwise an animated pour leaves it right under the hand, and a
	// pour by the arms puts it beside the carrier.
	if (IsValid(Carrier))
	{
		if (!bPutDown && IsPouredByAnimation() && IsValid(Definition))
		{
			PutDownUnderHand();
		}
		else if (!bPutDown)
		{
			PutDownBeside(Carrier);
		}
		Carrier->SetCarriedGasCan(nullptr);
	}
	Carrier = nullptr;
	bPutDown = false;
	bPouredOut = false;
	State = EEvacGasCanState::Empty;
	ApplyState();
	ForceNetUpdate();
}

void AEvacGasCan::Refill()
{
	if (!HasAuthority() || State != EEvacGasCanState::Empty)
	{
		return;
	}
	UE_LOG(LogEvac, Log, TEXT("%s: full again, anyone can take it"), *GetName());
	State = EEvacGasCanState::OnGround;
	Interactable->SetInteractionEnabled(true);
	ApplyState();
	ForceNetUpdate();
}

void AEvacGasCan::Drop()
{
	AEvacSurvivorCharacter* From = Carrier;
	if (!HasAuthority() || !IsValid(From) || (State != EEvacGasCanState::Carried && State != EEvacGasCanState::Pouring))
	{
		return;
	}
	if (bPouredOut)
	{
		// The carrier went down with an already empty can in hand: the fuel is in the tank.
		EndPouring();
		return;
	}
	if (!bPutDown)
	{
		PutDownBeside(From);
	}
	UE_LOG(LogEvac, Log, TEXT("%s: dropped by %s"), *GetName(), *From->GetName());

	From->SetCarriedGasCan(nullptr);
	Carrier = nullptr;
	bPutDown = false;
	State = EEvacGasCanState::OnGround;
	Interactable->SetInteractionEnabled(true);
	ApplyState();
	ForceNetUpdate();
}

void AEvacGasCan::PutDownBeside(const AEvacSurvivorCharacter* From)
{
	if (!IsValid(From))
	{
		return;
	}
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacGasCanDrop), /*bInTraceComplex=*/false, this);
	Params.AddIgnoredActor(From);
	const FVector Middle = From->GetActorLocation();
	FVector Side = Middle + From->GetActorRightVector() * EvacGasCan::DropSideOffset;
	const FCollisionShape Shape = FCollisionShape::MakeSphere(EvacGasCan::HalfWidth);
	if (GetWorld()->SweepTestByChannel(Middle, Side, FQuat::Identity, ECC_Visibility, Shape, Params))
	{
		// A wall or a vehicle is right at that side, so the can goes under the carrier.
		Side = Middle;
	}
	// The can's origin is its bottom.
	FVector Floor = Side - FVector(0.f, 0.f, From->GetSimpleCollisionHalfHeight());
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Side, Side - FVector(0.f, 0.f, EvacGasCan::FloorSearchDepth), ECC_Visibility, Params))
	{
		Floor = Hit.ImpactPoint;
	}
	SetActorLocationAndRotation(Floor, FRotator(0.f, From->GetActorRotation().Yaw, 0.f), /*bSweep=*/false, /*OutSweepHitResult=*/nullptr,
		ETeleportType::TeleportPhysics);
}

void AEvacGasCan::OnRep_State()
{
	ApplyState();
}

void AEvacGasCan::ApplyState()
{
	UAnimSequence* PourAnimation = IsValid(Definition) ? Definition->PourAnimation.Get() : nullptr;

	// In the hand the can must not block the camera boom. Elsewhere traces hit it.
	const bool bInHand = (State == EEvacGasCanState::Carried || State == EEvacGasCanState::Pouring) && !bPutDown;
	Mesh->SetCollisionEnabled(bInHand ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);

	// Hold the first frame of the pouring animation, where the can hangs as it should in the hand. On the floor the mesh is
	// offset so that this frame's bone, the bottom of the can, stands upright on the root.
	Mesh->SetAnimation(PourAnimation);
	Mesh->SetPosition(0.f, /*bFireNotifies=*/false);
	Mesh->Stop();
	const bool bAsCarried = bInHand || !IsValid(Definition);
	Mesh->SetRelativeTransform(bAsCarried ? FTransform::Identity : Definition->CarriedBone.Inverse());

	if (State == EEvacGasCanState::Pouring && bPourByArms && IsValid(PourTank))
	{
		PourTank->GetFuelTank()->NotePouring(this);
	}
	if (State == EEvacGasCanState::Pouring)
	{
		if (!IsValid(PourAudio) && IsValid(Definition) && IsValid(Definition->PourSound))
		{
			// The sound is as long as the animation. It is sped up to fit the hold, and a machine that learns of the pour late
			// starts it partway through.
			const float Length = IsValid(PourAnimation) ? PourAnimation->GetPlayLength() : PourHold;
			const float Rate = FMath::Max(Length / PourHold, EvacGasCan::SlowestSound);
			const float StartTime = FMath::Clamp(GetPourTime() * Rate, 0.f, Length);
			PourAudio = UGameplayStatics::SpawnSoundAttached(Definition->PourSound, Mesh, NAME_None, FVector::ZeroVector,
				EAttachLocation::KeepRelativeOffset, /*bStopWhenAttachedToDestroyed=*/true, /*VolumeMultiplier=*/1.f,
				/*PitchMultiplier=*/Rate, StartTime, UEvacAudioSettings::GetNearAttenuation());
		}
	}
	else if (IsValid(PourAudio))
	{
		PourAudio->FadeOut(EvacGasCan::SoundFadeOutTime, /*FadeVolumeLevel=*/0.f);
		PourAudio = nullptr;
	}
}
