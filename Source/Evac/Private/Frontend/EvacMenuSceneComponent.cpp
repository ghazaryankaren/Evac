#include "Frontend/EvacMenuSceneComponent.h"

#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Components/LightComponent.h"
#include "Engine/Light.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Evac.h"
#include "EvacPlayerState.h"
#include "Frontend/EvacLobbyGameState.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"

namespace EvacMenuScene
{
	/** Tags of the scene actors. A survivor light's tag ends in a number, a camera's in a name. */
	const FName BeaconTag(TEXT("MenuBeacon"));
	const TCHAR* SurvivorLightTag = TEXT("MenuSurvivorLight");
	const TCHAR* CameraPrefix = TEXT("CAM_");

	/** How long to look for missing actors after each request, and the time between two looks, s. */
	constexpr float SearchTime = 5.f;
	constexpr float SearchStep = 0.5f;

	/** A light with this number or a higher one has a mistake in its tag. */
	constexpr int32 MaxSurvivorLights = 8;
}

UEvacMenuSceneComponent::UEvacMenuSceneComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

float UEvacMenuSceneComponent::GetPickShare(const EEvacSurvivorPick Pick)
{
	// The scene has other lights too, so the values must be far apart for the pick to stand out.
	switch (Pick)
	{
	case EEvacSurvivorPick::Mine:
		return 2.f;
	case EEvacSurvivorPick::Teammate:
		return 1.3f;
	default:
		return 0.25f;
	}
}

APlayerController* UEvacMenuSceneComponent::GetPlayer() const
{
	const AHUD* HUD = Cast<AHUD>(GetOwner());
	return IsValid(HUD) ? HUD->GetOwningPlayerController() : nullptr;
}

void UEvacMenuSceneComponent::BeginPlay()
{
	Super::BeginPlay();
	SearchLeft = EvacMenuScene::SearchTime;
	NextSearch = 0.f;
}

void UEvacMenuSceneComponent::ViewCamera(const FName Tag)
{
	WantedCamera = Tag;
	SearchLeft = EvacMenuScene::SearchTime;
	NextSearch = 0.f;
	ApplyCamera();
}

void UEvacMenuSceneComponent::FindSceneActors()
{
	const UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return;
	}
	for (TActorIterator<ACameraActor> It(World); It; ++It)
	{
		for (const FName& Tag : It->Tags)
		{
			if (Tag.ToString().StartsWith(EvacMenuScene::CameraPrefix) && !Cameras.Contains(Tag))
			{
				Cameras.Add(Tag, *It);
			}
		}
	}
	for (TActorIterator<ALight> It(World); It; ++It)
	{
		for (const FName& Tag : It->Tags)
		{
			AddTaggedLight(It->GetLightComponent(), Tag);
		}
	}
}

void UEvacMenuSceneComponent::AddTaggedLight(ULightComponent* Light, const FName Tag)
{
	if (!IsValid(Light))
	{
		return;
	}
	const FString Name = Tag.ToString();
	if (Tag == EvacMenuScene::BeaconTag && !Beacon.IsValid())
	{
		Beacon = Light;
		BeaconFull = Light->Intensity;
	}
	else if (Name.StartsWith(EvacMenuScene::SurvivorLightTag))
	{
		const int32 Index = FCString::Atoi(*Name.RightChop(FCString::Strlen(EvacMenuScene::SurvivorLightTag)));
		if (Index < 0 || Index >= EvacMenuScene::MaxSurvivorLights)
		{
			return;
		}
		if (SurvivorLights.Num() <= Index)
		{
			SurvivorLights.SetNum(Index + 1);
		}
		SurvivorLights[Index] = Light;
		bPicksChanged = true;
	}
}

void UEvacMenuSceneComponent::ApplyCamera()
{
	APlayerController* Controller = GetPlayer();
	if (!IsValid(Controller) || WantedCamera.IsNone())
	{
		return;
	}
	if (!Cameras.FindRef(WantedCamera).IsValid())
	{
		FindSceneActors();
	}
	ACameraActor* Camera = Cameras.FindRef(WantedCamera).Get();
	if (!IsValid(Camera))
	{
		return;
	}
	const APlayerCameraManager* Manager = Controller->PlayerCameraManager;
	const bool bOnTheWay = IsValid(Manager) && Manager->PendingViewTarget.Target == Camera;
	if (bOnTheWay || Controller->GetViewTarget() == Camera)
	{
		// A second request would restart the blend.
		return;
	}
	Controller->SetViewTargetWithBlend(Camera, bSceneInView ? BlendTime : 0.f, VTBlend_Cubic);
	bSceneInView = true;
}

void UEvacMenuSceneComponent::OnLobbyChanged()
{
	bPicksChanged = true;
}

void UEvacMenuSceneComponent::ReadPicks()
{
	const UWorld* World = GetWorld();
	AEvacLobbyGameState* Lobby = IsValid(World) ? World->GetGameState<AEvacLobbyGameState>() : nullptr;
	const APlayerController* Controller = GetPlayer();
	if (!IsValid(Lobby) || !IsValid(Controller) || SurvivorLights.IsEmpty())
	{
		return;
	}
	if (!Lobby->OnLobbyChanged.IsBoundToObject(this))
	{
		Lobby->OnLobbyChanged.AddUObject(this, &UEvacMenuSceneComponent::OnLobbyChanged);
	}
	// On a guest, the player's own state can arrive after the lobby has reported its last change.
	const AEvacPlayerState* Own = Controller->GetPlayerState<AEvacPlayerState>();
	bPicksChanged = !IsValid(Own);
	const TArray<TObjectPtr<const UEvacSurvivorDefinition>>& Survivors = Lobby->GetSurvivors();
	WantedShares.Reset();
	for (int32 Index = 0; Index < SurvivorLights.Num(); ++Index)
	{
		const AEvacPlayerState* Holder = Survivors.IsValidIndex(Index) ? Lobby->FindHolder(Survivors[Index]) : nullptr;
		EEvacSurvivorPick Pick = EEvacSurvivorPick::Free;
		if (IsValid(Holder))
		{
			Pick = Holder == Own ? EEvacSurvivorPick::Mine : EEvacSurvivorPick::Teammate;
		}
		WantedShares.Add(GetPickShare(Pick));
	}
}

void UEvacMenuSceneComponent::UpdatePickLights(const float DeltaTime)
{
	if (bPicksChanged)
	{
		ReadPicks();
	}
	if (WantedShares.IsEmpty())
	{
		return;
	}
	SurvivorShares.SetNum(WantedShares.Num());
	const float Step = (GetPickShare(EEvacSurvivorPick::Mine) - GetPickShare(EEvacSurvivorPick::Free)) * DeltaTime / PickFadeTime;
	for (int32 Index = 0; Index < WantedShares.Num(); ++Index)
	{
		// The lobby opens with the picks lit; later changes fade.
		const float Wanted = WantedShares[Index];
		SurvivorShares[Index] = bSharesSet ? FMath::FInterpConstantTo(SurvivorShares[Index], Wanted, 1.f, Step) : Wanted;
		if (ULightComponent* Light = SurvivorLights[Index].Get())
		{
			Light->SetIntensity(SurvivorLightFull * SurvivorShares[Index]);
		}
	}
	bSharesSet = !bPicksChanged;
}

void UEvacMenuSceneComponent::UpdateBeacon()
{
	if (ULightComponent* Light = Beacon.Get())
	{
		// Rises and falls smoothly, like a rotating beacon seen from the side.
		const float Wave = 0.5f + 0.5f * FMath::Sin(UE_TWO_PI * SceneTime / BeaconPeriod);
		Light->SetIntensity(BeaconFull * FMath::Lerp(BeaconLow, 1.f, FMath::Square(Wave)));
	}
}

void UEvacMenuSceneComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!IsValid(GetPlayer()))
	{
		return;
	}
	SceneTime += DeltaTime;
	if (SearchLeft > 0.f)
	{
		SearchLeft -= DeltaTime;
		NextSearch -= DeltaTime;
		if (NextSearch <= 0.f)
		{
			NextSearch = EvacMenuScene::SearchStep;
			FindSceneActors();
			// Something else may have taken the view since then. On a guest, the arriving level resets it.
			ApplyCamera();
		}
		// Warn only when the search ends. Until then the scene may still be loading.
		if (SearchLeft <= 0.f && !WantedCamera.IsNone() && !Cameras.Contains(WantedCamera))
		{
			UE_LOG(LogEvac, Warning, TEXT("Menu: %s found no camera tagged %s in the scene, the view stays where it was"),
				*GetNameSafe(GetOwner()), *WantedCamera.ToString());
		}
	}
	UpdatePickLights(DeltaTime);
	UpdateBeacon();
}
