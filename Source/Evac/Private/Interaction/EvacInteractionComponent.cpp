#include "Interaction/EvacInteractionComponent.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Characters/EvacInputDefinition.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/World.h"
#include "Evac.h"
#include "EvacGameplayTags.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Interaction/EvacGameplayAbility_Interact.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionDefinition.h"
#include "Interaction/EvacInteractionScoring.h"
#include "Interaction/EvacInteractionSubsystem.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "UI/Common/EvacInputKeysSubsystem.h"
#include "UI/Game/EvacInteractionViewModel.h"
#include "Vehicle/EvacFuelTankComponent.h"
#include "Vehicle/EvacGasCan.h"
#include "Vehicle/EvacRiderComponent.h"
#include "Vehicle/EvacVehicle.h"
#include "Vehicle/EvacVehicleLockComponent.h"

namespace EvacInteractionComponent
{
	/** In viewport pixels. */
	constexpr float ScreenMargin = 60.f;

	/** The server's answer to a press may take this long on top of two round trips, s. */
	constexpr float AnswerTime = 0.35f;

	/** A worse connection than this does not keep the player without prompts any longer, s. */
	constexpr float WorstPing = 0.5f;

	/** Few targets are in range at once. */
	constexpr int32 UsualCandidates = 16;

	constexpr float SecondsPerMillisecond = 0.001f;
}

bool FEvacPressWait::IsOver(const FSituation& Now)
{
	if (Now.bBusy)
	{
		return false;
	}
	const float Ping = FMath::Clamp(Now.PingSeconds, 0.f, EvacInteractionComponent::WorstPing);
	const float LongestAnswer = EvacInteractionComponent::AnswerTime + 2.f * Ping;
	return Now.bServer || !Now.bThingLeft || Now.IdleSeconds >= LongestAnswer;
}

UEvacInteractionComponent::UEvacInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// Tick after the camera has moved in this frame, so that the prompt sits exactly on the target.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	bAutoActivate = false;

	// Created here, so that the player controller can hand it to the HUD whenever it gets the pawn, before or after BeginPlay.
	ViewModel = CreateDefaultSubobject<UEvacInteractionViewModel>(TEXT("PromptViewModel"));
}

void UEvacInteractionComponent::BeginPlay()
{
	Super::BeginPlay();

	Character = CastChecked<AEvacSurvivorCharacter>(GetOwner());
	UAbilitySystemComponent* AbilitySystem = Character->GetAbilitySystemComponent();
	AbilitySystem->AbilityActivatedCallbacks.AddUObject(this, &UEvacInteractionComponent::OnAbilityActivated);
	AbilitySystem->OnAbilityEnded.AddUObject(this, &UEvacInteractionComponent::OnAbilityEnded);
}

void UEvacInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UAbilitySystemComponent* AbilitySystem = Character->GetAbilitySystemComponent();
	AbilitySystem->AbilityActivatedCallbacks.RemoveAll(this);
	AbilitySystem->OnAbilityEnded.RemoveAll(this);
	Super::EndPlay(EndPlayReason);
}

void UEvacInteractionComponent::Deactivate()
{
	if (IsActive())
	{
		EndPress();
		SetFocus(/*NewFocused=*/nullptr, /*NewPressed=*/nullptr);
		ViewModel->SetPromptVisible(/*bInVisible=*/false);
	}
	Super::Deactivate();
}

void UEvacInteractionComponent::StartInteract()
{
	// A passenger gets out with the same button. The driver's input goes to the vehicle.
	if (Character->IsInVehicle())
	{
		Character->GetRider()->ServerRequestExit();
		return;
	}

	StartInteractWith(GetFocused());
}

void UEvacInteractionComponent::StartInteractWith(UEvacInteractableComponent* Target)
{
	// The focus may be on an object that only tells this character why it cannot be used.
	if (!IsValid(Target) || !Target->IsAvailableTo(Character))
	{
		return;
	}
	// Interactions with their own animation or spot are played standing, and nobody crouches with a gas can. The rest, such as
	// picking up a weapon from the floor, work from a crouch.
	const UEvacInteractionDefinition* Use = Target->GetDefinition();
	if (Character->bIsCrouched && IsValid(Use))
	{
		const bool bTakesGasCan = IsValid(Cast<AEvacGasCan>(Target->GetOwner()));
		const bool bHasMontage = IsValid(Use->HoldMontage) || IsValid(Use->GetFinishMontageFor(Character));
		if (bTakesGasCan || bHasMontage || Use->HasUseSpot())
		{
			Character->SetCrouched(false);
		}
	}

	// The event carries the target. For a predicted ability it travels to the server along with the activation.
	FGameplayEventData Payload;
	Payload.EventTag = UE::Evac::GameplayTags::Event_Interact;
	Payload.Instigator = Character;
	Payload.Target = Target->GetOwner();
	Payload.OptionalObject = Target;
	Character->GetAbilitySystemComponent()->HandleGameplayEvent(UE::Evac::GameplayTags::Event_Interact, &Payload);
}

void UEvacInteractionComponent::StopInteract()
{
	UAbilitySystemComponent* AbilitySystem = Character->GetAbilitySystemComponent();
	if (AbilitySystem->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Interacting))
	{
		const FGameplayTagContainer InteractTags(UE::Evac::GameplayTags::Ability_Interact);
		AbilitySystem->CancelAbilities(&InteractTags);
	}
}

void UEvacInteractionComponent::OnAbilityActivated(UGameplayAbility* Ability)
{
	// The local player always interacts with the target in focus, see StartInteract. A hold keeps its prompt, because the ring in
	// it fills up.
	UEvacInteractableComponent* Thing = Focused.Get();
	const bool bInteracts = IsValid(Cast<UEvacGameplayAbility_Interact>(Ability)) && IsActive();
	if (!bInteracts || !IsValid(Thing) || !IsValid(Thing->GetDefinition()) || Thing->GetDefinition()->IsHold())
	{
		return;
	}
	bPressed = true;
	PressIdleSince = -1.0;
	SetFocus(/*NewFocused=*/nullptr, Thing);
	// Hide it now rather than on the next tick, so that the prompt disappears in the frame of the press.
	ViewModel->SetPromptVisible(/*bInVisible=*/false);
}

void UEvacInteractionComponent::OnAbilityEnded(const FAbilityEndedData& Ended)
{
	// Canceled means refused, or that the walk did not reach the target. A successful press ends without it, and its animation
	// may be only about to start.
	if (bPressed && Ended.bWasCancelled && IsValid(Cast<UEvacGameplayAbility_Interact>(Ended.AbilityThatEnded)))
	{
		EndPress();
	}
}

void UEvacInteractionComponent::EndPress()
{
	bPressed = false;
	SetFocus(Focused.Get(), /*NewPressed=*/nullptr);
	PressIdleSince = -1.0;
	TimeToNextSelection = 0.f;
}

bool UEvacInteractionComponent::TrackPress()
{
	const UAbilitySystemComponent* AbilitySystem = Character->GetAbilitySystemComponent();
	// Also true at the end of a hold: the target is already used, and its last animation is playing out.
	const bool bFinishing = AbilitySystem->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_FinishingInteraction);
	if (!bPressed)
	{
		return bFinishing;
	}
	const bool bInteracting = AbilitySystem->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Interacting);
	const bool bBusy = bFinishing || bInteracting;
	const double Now = GetWorld()->GetTimeSeconds();
	if (bBusy)
	{
		PressIdleSince = -1.0;
	}
	else if (PressIdleSince < 0.0)
	{
		PressIdleSince = Now;
	}
	const UEvacInteractableComponent* Thing = Pressed.Get();
	const APlayerState* PlayerState = Character->GetPlayerState();
	FEvacPressWait::FSituation Situation;
	Situation.bBusy = bBusy;
	Situation.bServer = Character->HasAuthority();
	Situation.bThingLeft = IsValid(Thing) && Thing->IsAvailableTo(Character);
	Situation.IdleSeconds = bBusy ? 0.f : static_cast<float>(Now - PressIdleSince);
	const float PingMs = IsValid(PlayerState) ? PlayerState->GetPingInMilliseconds() : 0.f;
	Situation.PingSeconds = PingMs * EvacInteractionComponent::SecondsPerMillisecond;
	if (!FEvacPressWait::IsOver(Situation))
	{
		return true;
	}
	EndPress();
	return false;
}

void UEvacInteractionComponent::BeginHoldProgress(const float Duration, const float ShareDone /*= 0.f*/)
{
	HoldShareBefore = FMath::Clamp(ShareDone, 0.f, 1.f);
	bHolding = true;
	HoldDuration = Duration;
	HoldStartTime = GetWorld()->GetTimeSeconds();
}

void UEvacInteractionComponent::EndHoldProgress()
{
	bHolding = false;
	bHoldDone = false;
	// Search again right away: once a door opens, its prompt must disappear without a delay.
	TimeToNextSelection = 0.f;
}

void UEvacInteractionComponent::CompleteHoldProgress()
{
	bHolding = false;
	bHoldDone = true;
	SetFocus(/*NewFocused=*/nullptr, Pressed.Get());
}

void UEvacInteractionComponent::TickComponent(const float DeltaTime, const ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Inside a vehicle nothing around is offered, because the button gets the passenger out. A press that led here is over.
	const bool bOffers = !Character->IsInVehicle();
	if (!bOffers && bPressed)
	{
		EndPress();
	}
	// Nothing is offered either while the character walks to a pressed target and uses it, or while the animation of a finished
	// hold plays on.
	if (!bOffers || bHoldDone || TrackPress())
	{
		SetFocus(/*NewFocused=*/nullptr, Pressed.Get());
		ViewModel->SetPromptVisible(/*bInVisible=*/false);
		return;
	}

	TimeToNextSelection -= DeltaTime;
	if (TimeToNextSelection <= 0.f && !bHolding)
	{
		TimeToNextSelection = SelectionInterval;
		UpdateFocus();
	}
	UpdateViewModel();
}

void UEvacInteractionComponent::SetFocus(UEvacInteractableComponent* NewFocused, UEvacInteractableComponent* NewPressed)
{
	// A target that was taken and destroyed already reads as null, but the listeners have not been told.
	const bool bGone = Focused.IsStale() || Pressed.IsStale();
	if (!bGone && Focused.Get() == NewFocused && Pressed.Get() == NewPressed)
	{
		return;
	}
	Focused = NewFocused;
	Pressed = NewPressed;
	UE_LOG(LogEvac, VeryVerbose, TEXT("Event: OnFocusChanged %s, focused %s, pressed %s"), *GetNameSafe(GetOwner()),
		*GetNameSafe(NewFocused), *GetNameSafe(NewPressed));
	OnFocusChanged.Broadcast();
}

void UEvacInteractionComponent::UpdateFocus()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacInteractionComponent::UpdateFocus);
	const APlayerController* PlayerController = Cast<APlayerController>(Character->GetController());
	const UEvacInteractionSubsystem* Subsystem = UEvacInteractionSubsystem::Get(this);
	// A survivor who is down or getting up cannot use anything, so nothing is offered.
	if (!IsValid(PlayerController) || !IsValid(Subsystem) || Character->IsDead() || Character->IsGettingUp())
	{
		SetFocus(/*NewFocused=*/nullptr, Pressed.Get());
		return;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const FVector ViewDirection = ViewRotation.Vector();

	TArray<UEvacInteractableComponent*, TInlineAllocator<EvacInteractionComponent::UsualCandidates>> Candidates;
	TArray<float, TInlineAllocator<EvacInteractionComponent::UsualCandidates>> Angles;
	int32 CurrentIndex = INDEX_NONE;

	for (const TWeakObjectPtr<UEvacInteractableComponent>& Entry : Subsystem->GetInteractables())
	{
		UEvacInteractableComponent* Interactable = Entry.Get();
		if (!IsValid(Interactable) || !Interactable->IsInRange(Character))
		{
			continue;
		}
		// A target that refuses this character with a reason still gets the focus, so that its prompt can say why.
		if (!Interactable->IsAvailableTo(Character) && Interactable->GetRefusalFor(Character).IsEmpty())
		{
			continue;
		}

		const float Angle = UE::Evac::Interaction::GetAimAngle(ViewLocation, ViewDirection, Interactable->GetComponentLocation());
		// The trace is the expensive part, so it comes last.
		if (Angle > MaxAimAngle || !Interactable->IsVisibleFrom(ViewLocation, Character))
		{
			continue;
		}

		if (Interactable == Focused.Get())
		{
			CurrentIndex = Candidates.Num();
		}
		Candidates.Add(Interactable);
		Angles.Add(Angle);
	}

	const int32 Chosen = UE::Evac::Interaction::ChooseTarget(Angles, CurrentIndex, SwitchAngleThreshold);
	SetFocus(Candidates.IsValidIndex(Chosen) ? Candidates[Chosen] : nullptr, Pressed.Get());
}

void UEvacInteractionComponent::UpdateViewModel()
{
	UpdateFuelBar();
	const UEvacInteractableComponent* Target = Focused.Get();
	const APlayerController* PlayerController = Cast<APlayerController>(Character->GetController());

	// A target that another player has just taken loses its prompt before the next selection.
	const bool bHasDefinition = IsValid(Target) && IsValid(Target->GetDefinition());
	const bool bUsable = bHasDefinition && (bHolding || Target->IsAvailableTo(Character));
	const bool bMayRefuse = IsValid(Target) && !bUsable;
	const FText Refusal = bMayRefuse ? Target->GetRefusalFor(Character) : FText::GetEmpty();

	FVector2D ScreenPosition;
	const bool bShows = bUsable || !Refusal.IsEmpty();
	if (!bShows
		|| !IsValid(PlayerController)
		|| !PlayerController->ProjectWorldLocationToScreen(Target->GetComponentLocation(), ScreenPosition,
			/*bPlayerViewportRelative=*/true))
	{
		ViewModel->SetPromptVisible(/*bInVisible=*/false);
		return;
	}

	int32 ViewportWidth = 0;
	int32 ViewportHeight = 0;
	PlayerController->GetViewportSize(ViewportWidth, ViewportHeight);
	const float Margin = EvacInteractionComponent::ScreenMargin;
	ScreenPosition.X = FMath::Clamp(ScreenPosition.X, Margin, FMath::Max(Margin, ViewportWidth - Margin));
	ScreenPosition.Y = FMath::Clamp(ScreenPosition.Y, Margin, FMath::Max(Margin, ViewportHeight - Margin));

	ViewModel->SetScreenPosition(ScreenPosition);
	if (!Refusal.IsEmpty())
	{
		ShowRefusal(Refusal);
		ReportLockedVehicle(Target);
		return;
	}
	if (const UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(PlayerController))
	{
		const UInputAction* Interact = Character->GetInputDefinition()->InteractAction;
		ViewModel->SetKey(Keys->GetKeyFor(Interact));
		ViewModel->SetKeyText(Keys->GetKeyTextFor(Interact));
	}
	ViewModel->SetActionText(Target->GetActionTextFor(Character));
	ViewModel->SetHold(Target->GetDefinition()->IsHold());
	ViewModel->SetRefuseText(FText::GetEmpty());
	ViewModel->SetProgressVisible(bHolding);
	float Progress = 0.f;
	if (bHolding && HoldDuration > 0.f)
	{
		const float Done = FMath::Clamp((GetWorld()->GetTimeSeconds() - HoldStartTime) / HoldDuration, 0.f, 1.f);
		Progress = FMath::Lerp(HoldShareBefore, 1.f, Done);
	}
	ViewModel->SetHoldProgress(Progress);
	ViewModel->SetPromptVisible(/*bInVisible=*/true);
}

void UEvacInteractionComponent::ShowRefusal(const FText& Refusal)
{
	ViewModel->SetActionText(FText::GetEmpty());
	ViewModel->SetHold(/*bInHold=*/false);
	ViewModel->SetRefuseText(Refusal);
	ViewModel->SetProgressVisible(/*bInVisible=*/false);
	ViewModel->SetHoldProgress(0.f);
	ViewModel->SetPromptVisible(/*bInVisible=*/true);
}

void UEvacInteractionComponent::UpdateFuelBar()
{
	const UEvacInteractableComponent* Target = Focused.Get();
	const AEvacVehicle* Vehicle = IsValid(Target) ? Cast<AEvacVehicle>(Target->GetOwner()) : nullptr;
	const bool bAtCap = IsValid(Vehicle) && Vehicle->GetFuelTank()->IsCap(Target);
	ViewModel->SetFuelVisible(bAtCap);
	ViewModel->SetFuelShare(bAtCap ? Vehicle->GetFuelTank()->GetShare() : 0.f);
}

void UEvacInteractionComponent::ReportLockedVehicle(const UEvacInteractableComponent* Refused)
{
	AEvacVehicle* Vehicle = IsValid(Refused) ? Cast<AEvacVehicle>(Refused->GetOwner()) : nullptr;
	if (bToldVehicleLocked || !IsValid(Vehicle) || !Vehicle->GetLock()->IsLocked() || Vehicle->GetFuelTank()->IsCap(Refused))
	{
		return;
	}
	bToldVehicleLocked = true;
	Character->GetRider()->ServerNoteLocked(Vehicle);
}
