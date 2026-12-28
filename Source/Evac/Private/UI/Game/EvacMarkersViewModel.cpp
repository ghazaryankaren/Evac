#include "UI/Game/EvacMarkersViewModel.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Engine/World.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "EvacGameState.h"
#include "EvacUIText.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Objectives/EvacMarkerIcons.h"
#include "Objectives/EvacObjectiveSet.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "TimerManager.h"
#include "UI/Game/EvacMarkerPlacement.h"
#include "Vehicle/EvacRiderComponent.h"
#include "Waves/EvacHelicopter.h"
#include "World/EvacCharacterSubsystem.h"
#include "World/EvacExplosiveBarrel.h"
#include "World/EvacMissionSubsystem.h"

namespace EvacMarkersViewModel
{
	AEvacGameState* GetGameState(const UWorld* World)
	{
		return IsValid(World) ? World->GetGameState<AEvacGameState>() : nullptr;
	}
}

void UEvacMarkersViewModel::Follow(AEvacSurvivorCharacter* NewSurvivor)
{
	// How often to pick the nearest target again, s. Objects are taken, broken and moved, and the player moves too.
	constexpr float ObjectiveInterval = 0.5f;
	constexpr float BarrelInterval = 0.25f;
	const bool bNobodyAlready = !IsValid(NewSurvivor) && Survivor.IsExplicitlyNull();
	if (bNobodyAlready || (IsValid(NewSurvivor) && Survivor == NewSurvivor))
	{
		return;
	}
	Unfollow();
	const UWorld* World = GetWorld();
	AEvacGameState* GameState = EvacMarkersViewModel::GetGameState(World);
	if (!IsValid(NewSurvivor) || !IsValid(GameState))
	{
		return;
	}
	Survivor = NewSurvivor;
	GameState->OnMatchPhaseChanged.AddUObject(this, &UEvacMarkersViewModel::OnMatchPhaseChanged);
	GameState->OnObjectiveChanged.AddUObject(this, &UEvacMarkersViewModel::OnObjectiveChanged);
	NewSurvivor->GetRider()->OnVehicleChanged.AddUObject(this, &UEvacMarkersViewModel::OnObjectiveChanged);
	NewSurvivor->OnCarriedGasCanChanged.AddUObject(this, &UEvacMarkersViewModel::OnObjectiveChanged);
	// A player who already has a weapon skips the step of taking one.
	NewSurvivor->GetEquipment()->OnInventoryChanged.AddUObject(this, &UEvacMarkersViewModel::OnObjectiveChanged);
	NewSurvivor->GetInteraction()->OnFocusChanged.AddUObject(this, &UEvacMarkersViewModel::OnObjectiveChanged);
	if (UEvacCharacterSubsystem* Characters = UEvacCharacterSubsystem::Get(this))
	{
		Characters->OnSurvivorsChanged.AddUObject(this, &UEvacMarkersViewModel::OnSurvivorsChanged);
	}
	FTimerManager& Timers = World->GetTimerManager();
	Timers.SetTimer(ObjectiveTimerHandle, this, &UEvacMarkersViewModel::RefreshObjective, ObjectiveInterval, /*InbLoop=*/true);
	Timers.SetTimer(BarrelTimerHandle, this, &UEvacMarkersViewModel::RefreshBarrel, BarrelInterval, /*InbLoop=*/true);
	OnSurvivorsChanged();
}

void UEvacMarkersViewModel::Unfollow()
{
	StopTimers();
	if (AEvacGameState* GameState = EvacMarkersViewModel::GetGameState(GetWorld()))
	{
		GameState->OnMatchPhaseChanged.RemoveAll(this);
		GameState->OnObjectiveChanged.RemoveAll(this);
	}
	if (UEvacCharacterSubsystem* Characters = UEvacCharacterSubsystem::Get(this))
	{
		Characters->OnSurvivorsChanged.RemoveAll(this);
	}
	for (AEvacSurvivorCharacter* Each : AEvacSurvivorCharacter::FindAll(this))
	{
		Each->OnDownChanged.RemoveAll(this);
		Each->OnSurvivorChanged.RemoveAll(this);
	}
	if (AEvacExplosiveBarrel* Barrel = MarkedBarrel.Get(); IsValid(Barrel))
	{
		Barrel->OnExploded.RemoveAll(this);
	}
	MarkedBarrel.Reset();
	for (FEvacMarker& Each : Markers)
	{
		Each = FEvacMarker();
	}
	AEvacSurvivorCharacter* Followed = Survivor.Get();
	Survivor.Reset();
	if (!IsValid(Followed))
	{
		return;
	}
	Followed->GetRider()->OnVehicleChanged.RemoveAll(this);
	Followed->OnCarriedGasCanChanged.RemoveAll(this);
	Followed->GetEquipment()->OnInventoryChanged.RemoveAll(this);
	Followed->GetInteraction()->OnFocusChanged.RemoveAll(this);
}

void UEvacMarkersViewModel::StopTimers()
{
	const UWorld* World = GetWorld();
	if (IsValid(World))
	{
		World->GetTimerManager().ClearTimer(ObjectiveTimerHandle);
		World->GetTimerManager().ClearTimer(BarrelTimerHandle);
	}
}

bool UEvacMarkersViewModel::TryGetPlace(const EEvacMarker InMarker, FVector& OutPlace, double& OutDistance) const
{
	const FEvacMarker& Marker = Get(InMarker);
	const AEvacSurvivorCharacter* Followed = Survivor.Get();
	const AActor* Target = Marker.Target.Get();
	const USceneComponent* Anchor = Marker.Anchor.Get();
	if (!IsValid(Followed) || !IsValid(Target) || !IsValid(Anchor))
	{
		return false;
	}
	const FVector From = Followed->GetActorLocation();
	OutPlace = Anchor->GetComponentTransform().TransformPosition(Marker.Offset);
	OutDistance = InMarker == EEvacMarker::Objective ? GetObjectiveDistance(From) : FVector::Dist(From, Target->GetActorLocation());
	return OutDistance >= Marker.HideDistance;
}

double UEvacMarkersViewModel::GetObjectiveDistance(const FVector& From) const
{
	const AActor* Target = Get(EEvacMarker::Objective).Target.Get();
	const TInlineComponentArray<UEvacInteractableComponent*> Spots(Target);
	return FEvacMarkerPlacement::GetDistanceToReach(Target, From, ObjectiveBounds, ObjectiveCap.Get(), Spots);
}

void UEvacMarkersViewModel::OnMatchPhaseChanged(const EEvacMatchPhase NewPhase)
{
	RefreshObjective();
}

void UEvacMarkersViewModel::OnObjectiveChanged()
{
	RefreshObjective();
}

void UEvacMarkersViewModel::OnBarrelExploded()
{
	RefreshBarrel();
}

void UEvacMarkersViewModel::OnSurvivorChanged()
{
	RefreshObjective();
	RefreshTeammate();
	RefreshBarrel();
}

void UEvacMarkersViewModel::OnSurvivorsChanged()
{
	for (AEvacSurvivorCharacter* Each : AEvacSurvivorCharacter::FindAll(this))
	{
		Each->OnDownChanged.RemoveAll(this);
		Each->OnSurvivorChanged.RemoveAll(this);
		Each->OnDownChanged.AddUObject(this, &UEvacMarkersViewModel::OnSurvivorChanged);
		Each->OnSurvivorChanged.AddUObject(this, &UEvacMarkersViewModel::OnSurvivorChanged);
	}
	OnSurvivorChanged();
}

void UEvacMarkersViewModel::RefreshObjective()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacMarkersViewModel::RefreshObjective);
	// The marker hides this close to where the player has to get, measured on the ground plane, cm.
	constexpr float HideDistance = 150.f;
	FEvacMarker& Marker = Edit(EEvacMarker::Objective);
	Marker = FEvacMarker();
	const AEvacSurvivorCharacter* Followed = Survivor.Get();
	if (!IsValid(Followed) || Followed->IsDead())
	{
		return;
	}
	const AActor* Thing = PickObjectiveThing(Marker.Name, Marker.Icon);
	if (!IsValid(Thing) || IsPromptAt(Thing))
	{
		return;
	}

	const TInlineComponentArray<UEvacInteractableComponent*> Spots(Thing);
	const UEvacInteractableComponent* Cap = FEvacMarkerPlacement::FindFuelCap(Thing, Followed, Spots);
	const USceneComponent* Anchor = Thing->GetRootComponent();
	if (IsValid(Cap))
	{
		// The fuel cap is out of reach from the ground, so its marker stays until the prompt takes over.
		Marker.Name = UE_EVAC_UI_TEXT("HUD.MarkerFuelCap");
		Marker.Icon = FEvacMarkerIcons::Gas;
		Anchor = Cap;
	}
	else
	{
		Marker.HideDistance = HideDistance;
		// A pushed object moves its body with the spot on it, and its root may stay behind.
		Anchor = Spots.IsEmpty() ? Anchor : Spots[0];
	}
	if (!IsValid(Anchor))
	{
		return;
	}
	ObjectiveCap = Cap;
	ObjectiveBounds = Thing->GetComponentsBoundingBox(/*bNonColliding=*/false);
	const FVector Place = FEvacMarkerPlacement::GetPlaceOver(Thing, ObjectiveBounds, Cap);
	Marker.Offset = Anchor->GetComponentTransform().InverseTransformPosition(Place);
	Marker.Anchor = Anchor;
	Marker.Target = Thing;
}

const AActor* UEvacMarkersViewModel::PickObjectiveThing(FText& OutName, FName& OutIcon)
{
	const AEvacSurvivorCharacter* Followed = Survivor.Get();
	const AEvacGameState* GameState = EvacMarkersViewModel::GetGameState(GetWorld());
	if (!IsValid(Followed) || !IsValid(GameState))
	{
		return nullptr;
	}
	if (GameState->GetPhase() == EEvacMatchPhase::InProgress)
	{
		const FEvacObjectiveStep* Step = GameState->GetObjectiveFor(Followed);
		if (Step == nullptr || Step->MarkerActorTag.IsNone())
		{
			return nullptr;
		}
		OutName = Step->MarkerText;
		OutIcon = Step->MarkerIcon;
		return FindNearestTagged(Step->MarkerActorTag);
	}
	const UEvacMissionSubsystem* Things = UEvacMissionSubsystem::Get(this);
	if (GameState->GetPhase() != EEvacMatchPhase::Boarding || !IsValid(Things))
	{
		return nullptr;
	}
	// After the hold, the marker leads to the helicopter's door.
	OutName = UE_EVAC_UI_TEXT("HUD.MarkerHelicopter");
	OutIcon = FEvacMarkerIcons::Helicopter;
	const AEvacHelicopter* Helicopter = Things->GetHelicopter();
	const bool bAboard = IsValid(Helicopter) && Followed->GetCurrentVehicle() == Helicopter;
	return bAboard ? nullptr : Helicopter;
}

const AActor* UEvacMarkersViewModel::FindNearestTagged(const FName Tag)
{
	const AActor* Nearest = Tag == CandidatesTag ? PickNearestCandidate() : nullptr;
	if (!IsValid(Nearest))
	{
		// This goes through every actor in the world, so it runs only for a new tag or while there is nothing to mark.
		TArray<AActor*> Tagged;
		UGameplayStatics::GetAllActorsWithTag(this, Tag, Tagged);
		Candidates.Reset(Tagged.Num());
		for (const AActor* Each : Tagged)
		{
			Candidates.Add(Each);
		}
		CandidatesTag = Tag;
		Nearest = PickNearestCandidate();
	}
	return Nearest;
}

const AActor* UEvacMarkersViewModel::PickNearestCandidate() const
{
	const AEvacSurvivorCharacter* Followed = Survivor.Get();
	if (!IsValid(Followed))
	{
		return nullptr;
	}
	const AActor* Nearest = nullptr;
	double NearestSquared = TNumericLimits<double>::Max();
	for (const TWeakObjectPtr<const AActor>& Entry : Candidates)
	{
		const AActor* Each = Entry.Get();
		if (!IsValid(Each) || Each->IsHidden())
		{
			continue;
		}
		const double Squared = FVector::DistSquared(Each->GetActorLocation(), Followed->GetActorLocation());
		if (Squared < NearestSquared)
		{
			Nearest = Each;
			NearestSquared = Squared;
		}
	}
	return Nearest;
}

bool UEvacMarkersViewModel::IsPromptAt(const AActor* Thing) const
{
	const AEvacSurvivorCharacter* Followed = Survivor.Get();
	const UEvacInteractionComponent* Interaction = IsValid(Followed) ? Followed->GetInteraction() : nullptr;
	if (!IsValid(Interaction))
	{
		return false;
	}
	// An object just pressed counts too: its prompt is already gone while the survivor walks to it, and the marker must not come
	// back in the meantime.
	const UEvacInteractableComponent* Focused = Interaction->GetPressed();
	if (!IsValid(Focused))
	{
		Focused = Interaction->GetFocused();
	}
	return IsValid(Focused) && Focused->GetOwner() == Thing;
}

void UEvacMarkersViewModel::RefreshTeammate()
{
	// Marker height above the center of the capsule, cm.
	constexpr float MarkerHeight = 60.f;
	// Closer than this the revive prompt is enough, cm.
	constexpr float HideDistance = 300.f;
	FEvacMarker& Marker = Edit(EEvacMarker::Teammate);
	Marker = FEvacMarker();
	const AEvacSurvivorCharacter* Followed = Survivor.Get();
	if (!IsValid(Followed) || Followed->IsDead())
	{
		return;
	}
	for (const AEvacSurvivorCharacter* Each : AEvacSurvivorCharacter::FindAll(this))
	{
		if (Each != Followed && Each->IsDead())
		{
			const UEvacSurvivorDefinition* Who = Each->GetSurvivor();
			Marker.Name = IsValid(Who) ? Who->DisplayName : FText::GetEmpty();
			Marker.HideDistance = HideDistance;
			Marker.Offset = FVector(0.f, 0.f, MarkerHeight);
			Marker.Anchor = Each->GetRootComponent();
			Marker.Target = Each;
			return;
		}
	}
}

void UEvacMarkersViewModel::RefreshBarrel()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacMarkersViewModel::RefreshBarrel);
	const AEvacSurvivorCharacter* Followed = Survivor.Get();
	const UEvacMissionSubsystem* Things = UEvacMissionSubsystem::Get(this);
	AEvacExplosiveBarrel* Nearest = nullptr;
	if (IsValid(Followed) && !Followed->IsDead() && IsValid(Things))
	{
		const FVector From = Followed->GetActorLocation();
		double NearestSquared = TNumericLimits<double>::Max();
		for (AEvacExplosiveBarrel* Each : Things->GetBarrels())
		{
			const double Squared = FVector::DistSquared(Each->GetActorLocation(), From);
			if (Squared < NearestSquared && Each->IsMarkedFrom(From))
			{
				Nearest = Each;
				NearestSquared = Squared;
			}
		}
	}

	// Removes the marker on the explosion instead of on the next search.
	if (AEvacExplosiveBarrel* Before = MarkedBarrel.Get(); IsValid(Before))
	{
		Before->OnExploded.RemoveAll(this);
	}
	MarkedBarrel = Nearest;
	FEvacMarker& Marker = Edit(EEvacMarker::Barrel);
	Marker = FEvacMarker();
	if (IsValid(Nearest) && IsValid(Nearest->GetRootComponent()))
	{
		Nearest->OnExploded.AddUObject(this, &UEvacMarkersViewModel::OnBarrelExploded);
		Marker.Name = UE_EVAC_UI_TEXT("HUD.ShootBarrel");
		Marker.Offset = Nearest->GetRootComponent()->GetComponentTransform().InverseTransformPosition(Nearest->GetMarkLocation());
		Marker.Anchor = Nearest->GetRootComponent();
		Marker.Target = Nearest;
	}
}
