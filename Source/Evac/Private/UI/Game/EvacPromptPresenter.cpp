#include "UI/Game/EvacPromptPresenter.h"

#include "Characters/EvacInputDefinition.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Engine/World.h"
#include "EvacGameState.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/EvacInteractionComponent.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TimerManager.h"
#include "UI/Common/EvacInputKeysSubsystem.h"
#include "UI/Game/EvacInteractionPromptWidget.h"
#include "UI/Game/EvacInteractionViewModel.h"
#include "UI/Game/EvacPromptRules.h"
#include "Vehicle/EvacFuelTankComponent.h"
#include "Vehicle/EvacRiderComponent.h"
#include "Vehicle/EvacVehicle.h"
#include "Vehicle/EvacVehicleDefinition.h"
#include "Waves/EvacHelicopter.h"

UEvacPromptPresenter* UEvacPromptPresenter::Create(APlayerController* Player)
{
	UEvacPromptPresenter* Presenter = NewObject<UEvacPromptPresenter>(Player);
	// The test scripts find this prompt by its outer, the player.
	Presenter->SeatedPrompt = NewObject<UEvacInteractionViewModel>(Player);
	Presenter->SeatedPrompt->SetPointVisible(false);
	return Presenter;
}

void UEvacPromptPresenter::SetWidget(UEvacInteractionPromptWidget* InWidget)
{
	Widget = InWidget;
	Show(ShownPrompt);
}

void UEvacPromptPresenter::Follow(AEvacSurvivorCharacter* NewSurvivor)
{
	const APawn* NewPawn = GetOuterAPlayerController()->GetPawn();
	if (IsValid(NewSurvivor) && Survivor == NewSurvivor && Pawn == NewPawn)
	{
		return;
	}
	Unfollow();
	if (!IsValid(NewSurvivor))
	{
		Show(nullptr);
		return;
	}
	Survivor = NewSurvivor;
	Pawn = NewPawn;
	NewSurvivor->GetRider()->OnVehicleChanged.AddUObject(this, &UEvacPromptPresenter::OnVehicleChanged);
	if (UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(GetOuterAPlayerController()); IsValid(Keys))
	{
		Keys->OnKeysChanged.AddUObject(this, &UEvacPromptPresenter::OnKeysChanged);
	}
	Refresh();
}

void UEvacPromptPresenter::SetStandIn(UEvacInteractionViewModel* InStandIn)
{
	StandIn = InStandIn;
	Show(ShownPrompt);
}

void UEvacPromptPresenter::Unfollow()
{
	StopTimers();
	if (AEvacSurvivorCharacter* Followed = Survivor.Get(); IsValid(Followed))
	{
		Followed->GetRider()->OnVehicleChanged.RemoveAll(this);
	}
	if (UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(GetOuterAPlayerController()); IsValid(Keys))
	{
		Keys->OnKeysChanged.RemoveAll(this);
	}
	Survivor.Reset();
	Pawn.Reset();
}

void UEvacPromptPresenter::ShowRefusal(const FText& Reason)
{
	constexpr double ShowSeconds = 2.0;
	Refusal = Reason;
	RefusalUntil = GetWorld()->GetTimeSeconds() + ShowSeconds;
	Refresh();
}

void UEvacPromptPresenter::OnVehicleChanged()
{
	Refresh();
}

void UEvacPromptPresenter::OnKeysChanged()
{
	Refresh();
}

void UEvacPromptPresenter::Refresh()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacPromptPresenter::Refresh);
	const AEvacSurvivorCharacter* Followed = Survivor.Get();
	const UEvacInteractionComponent* Interaction = IsValid(Followed) ? Followed->GetInteraction() : nullptr;
	if (!IsValid(Interaction))
	{
		return;
	}
	const AEvacHelicopter* Helicopter = Cast<AEvacHelicopter>(Followed->GetCurrentVehicle());
	// On a guest the pawn may already be the vehicle before the survivor knows about the seat.
	const AEvacVehicle* Vehicle = Cast<AEvacVehicle>(Pawn.Get());
	if (!IsValid(Vehicle))
	{
		Vehicle = Cast<AEvacVehicle>(Followed->GetCurrentVehicle());
	}
	AboardWait.Update(HasToWait(Helicopter), GetWorld()->GetTimeSeconds());
	if (!IsValid(Helicopter) && !IsValid(Vehicle))
	{
		StopTimers();
		Show(Interaction->GetViewModel());
		return;
	}
	StartWatching();

	if (const UEvacInputKeysSubsystem* Keys = UEvacInputKeysSubsystem::Get(GetOuterAPlayerController()); IsValid(Keys))
	{
		const UInputAction* Interact = Followed->GetInputDefinition()->InteractAction;
		SeatedPrompt->SetKey(Keys->GetKeyFor(Interact));
		SeatedPrompt->SetKeyText(Keys->GetKeyTextFor(Interact));
	}
	FEvacSeatFacts Facts;
	if (IsValid(Helicopter))
	{
		AddHelicopterFacts(Helicopter, Facts);
	}
	else
	{
		AddVehicleFacts(Vehicle, Facts);
	}
	WriteSeated(Facts);
	Show(SeatedPrompt);
}

void UEvacPromptPresenter::StartWatching()
{
	constexpr float IntervalSeconds = 0.25f;
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	if (!Timers.IsTimerActive(WatchTimerHandle))
	{
		Timers.SetTimer(WatchTimerHandle, this, &UEvacPromptPresenter::Refresh, IntervalSeconds, /*InbLoop=*/true);
	}
}

void UEvacPromptPresenter::StopTimers()
{
	const UWorld* World = GetWorld();
	if (IsValid(World))
	{
		World->GetTimerManager().ClearTimer(WatchTimerHandle);
	}
}

void UEvacPromptPresenter::Show(UEvacInteractionViewModel* Prompt)
{
	if (Prompt != SeatedPrompt)
	{
		// Hide the seated prompt as well as unbinding it, for anything else that reads it.
		SeatedPrompt->SetPromptVisible(false);
	}
	ShownPrompt = Prompt;
	if (IsValid(Widget))
	{
		Widget->SetViewModel(GetSeenPrompt());
	}
}

UEvacInteractionViewModel* UEvacPromptPresenter::GetSeenPrompt() const
{
	return IsValid(StandIn) ? StandIn : ShownPrompt;
}

void UEvacPromptPresenter::WriteSeated(const FEvacSeatFacts& Facts)
{
	const FEvacSeatPrompt Prompt = FEvacPromptRules::Describe(Facts);
	SeatedPrompt->SetActionText(Prompt.Action);
	SeatedPrompt->SetHold(false);
	SeatedPrompt->SetRefuseText(Prompt.Refuse);
	SeatedPrompt->SetProgressVisible(false);
	SeatedPrompt->SetPromptVisible(!Prompt.Action.IsEmpty() || !Prompt.Refuse.IsEmpty());
}

void UEvacPromptPresenter::AddVehicleFacts(const AEvacVehicle* InVehicle, FEvacSeatFacts& OutFacts) const
{
	if (GetWorld()->GetTimeSeconds() < RefusalUntil)
	{
		OutFacts.Refusal = Refusal;
	}
	const UEvacVehicleDefinition* Definition = IsValid(InVehicle) ? InVehicle->GetDefinition() : nullptr;
	if (!IsValid(Definition))
	{
		return;
	}
	// A vehicle moving too fast to get out of has no prompt. If the player tries anyway, the server answers with a refusal.
	OutFacts.bExitOffered = FMath::Abs(InVehicle->GetForwardSpeedKmh()) <= Definition->ExitSpeedLimit;
	OutFacts.ExitAction = Definition->ExitActionText;
	if (Survivor == InVehicle->GetDriver() && !InVehicle->GetFuelTank()->IsFueled())
	{
		OutFacts.NoFuelNote = Definition->NoFuelText;
	}
}

void UEvacPromptPresenter::AddHelicopterFacts(const AEvacHelicopter* InHelicopter, FEvacSeatFacts& OutFacts) const
{
	if (!IsValid(InHelicopter))
	{
		return;
	}
	// Only the offer depends on the wait. The button itself gets the player out at any time before liftoff.
	const AEvacGameState* GameState = GetWorld()->GetGameState<AEvacGameState>();
	const bool bDeparting = IsValid(GameState) && GameState->IsDeparting();
	OutFacts.bExitOffered = !bDeparting && AboardWait.ShouldOfferExit(GetWorld()->GetTimeSeconds());
	OutFacts.ExitAction = InHelicopter->GetExitActionText();
}

bool UEvacPromptPresenter::HasToWait(const AEvacHelicopter* Helicopter) const
{
	if (!IsValid(Helicopter))
	{
		return false;
	}
	for (const AEvacSurvivorCharacter* Each : AEvacSurvivorCharacter::FindAll(GetWorld()))
	{
		if (Each->GetCurrentVehicle() == Helicopter)
		{
			continue;
		}
		FEvacAboardWait::EMissing Missing = Each->IsBot() ? FEvacAboardWait::EMissing::Bot : FEvacAboardWait::EMissing::Player;
		if (Each->IsDead())
		{
			Missing = FEvacAboardWait::EMissing::Fallen;
		}
		if (!FEvacAboardWait::CanComeItself(Missing, FVector::Dist(Each->GetActorLocation(), Helicopter->GetActorLocation())))
		{
			return true;
		}
	}
	return false;
}
