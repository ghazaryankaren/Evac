#include "Combat/EvacBlood.h"

#include "AbilitySystemComponent.h"
#include "Combat/EvacBloodSubsystem.h"
#include "Combat/EvacCombatTypes.h"
#include "Combat/EvacDamageExecution.h"
#include "Combat/EvacDamageLibrary.h"
#include "Combat/EvacSurfaceDecal.h"
#include "Components/DecalComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Characters/EvacCharacter.h"
#include "EvacGameState.h"
#include "EvacGameplayTags.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace EvacBlood
{
	const FName SprayScaleParameter(TEXT("User.Scale"));
}

bool FEvacBlood::ShouldDrawBlood(const AActor* Attacker, const AActor* Target)
{
	// A hit on a vehicle may wound its occupant, but the shot lands on metal, so there is no blood.
	const AEvacCharacter* Wounded = Cast<AEvacCharacter>(Target);
	if (!IsValid(Wounded))
	{
		return false;
	}
	// Nothing does damage after the match, see UEvacDamageLibrary::ApplyDamage.
	const UWorld* World = Wounded->GetWorld();
	const AEvacGameState* GameState = IsValid(World) ? World->GetGameState<AEvacGameState>() : nullptr;
	if (IsValid(GameState) && GameState->IsMatchOver())
	{
		return false;
	}
	EEvacTeam AttackerTeam = EEvacTeam::Survivors;
	EEvacTeam TargetTeam = EEvacTeam::Survivors;
	FEvacHitConditions Conditions;
	Conditions.bSameTeam = UEvacDamageLibrary::TryGetTeam(Attacker, AttackerTeam)
		&& UEvacDamageLibrary::TryGetTeam(Target, TargetTeam)
		&& AttackerTeam == TargetTeam;
	const UAbilitySystemComponent* TargetSystem = Wounded->GetAbilitySystemComponent();
	Conditions.bTargetInvulnerable = IsValid(TargetSystem)
		&& TargetSystem->HasMatchingGameplayTag(UE::Evac::GameplayTags::State_Invulnerable);
	return UEvacDamageExecution::CalculateDamage(1.f, Conditions) > 0.f;
}

void FEvacBlood::Spill(UWorld* World, const AActor* Attacker, const FVector& Point, const FVector& Normal, const FVector& Direction) const
{
	if (!IsValid(World) || !bEnabled)
	{
		return;
	}
	if (IsValid(Spray))
	{
		// Scale the system, not the component: the system sizes its particles by this parameter.
		if (UNiagaraComponent* Burst = UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Spray, Point,
				FRotationMatrix::MakeFromZ(Normal).Rotator(), FVector::OneVector, /*bAutoDestroy=*/true, /*bAutoActivate=*/false,
				ENCPoolMethod::AutoRelease))
		{
			Burst->SetVariableFloat(EvacBlood::SprayScaleParameter, SprayScale);
			Burst->Activate();
		}
	}
	if (MaxStains <= 0)
	{
		return;
	}

	// Traced on the visibility channel, which bodies, triggers and invisible walls ignore, so no stain hangs in midair on them.
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacBloodStain), /*bInTraceComplex=*/false, Attacker);
	FHitResult Wall;
	const bool bWall = World->LineTraceSingleByChannel(Wall, Point, Point + Direction * WallReach, ECC_Visibility, Params);
	if (bWall)
	{
		SpawnStain(World, Wall, WallStains, WallStainSize);
	}

	// Below the victim and slightly behind them, scattered so that a burst leaves a patch, but never past the wall, cm.
	constexpr float FarthestBehind = 60.f;
	constexpr float WallShare = 0.8f;
	constexpr float ScatterAtWall = 10.f;
	constexpr float ScatterInOpen = 25.f;
	// Smallest Z of the normal that still counts as a floor.
	constexpr float FlattestFloor = 0.5f;
	const float Behind = FMath::Min(FMath::FRandRange(0.f, FarthestBehind), bWall ? Wall.Distance * WallShare : FarthestBehind);
	const float Scatter = bWall ? ScatterAtWall : ScatterInOpen;
	const FVector Above = Point + Direction.GetSafeNormal2D() * Behind + FVector(FMath::RandPointInCircle(Scatter), 0.f);
	FHitResult Floor;
	if (World->LineTraceSingleByChannel(Floor, Above, Above - FVector::UpVector * FloorReach, ECC_Visibility, Params)
		&& Floor.ImpactNormal.Z > FlattestFloor)
	{
		SpawnStain(World, Floor, FloorStains, FloorStainSize);
	}
}

void FEvacBlood::SpawnStain(UWorld* World, const FHitResult& Surface, const TArray<TObjectPtr<UMaterialInterface>>& Materials,
	const FVector2D& Size) const
{
	if (!IsValid(World))
	{
		return;
	}
	UMaterialInterface* Material = Materials.Num() > 0 ? Materials[FMath::RandRange(0, Materials.Num() - 1)].Get() : nullptr;
	if (!IsValid(Material) || !IsValid(Surface.GetComponent()) || Surface.bStartPenetrating)
	{
		return;
	}
	UEvacBloodSubsystem* Stains = UEvacBloodSubsystem::Get(World);
	if (IsValid(Stains))
	{
		Stains->MakeRoom(MaxStains);
	}

	constexpr double Depth = 10.0;
	UDecalComponent* Stain = UE::Evac::SurfaceDecal::Spawn(World, Material, Surface, FMath::FRandRange(Size.X, Size.Y), Depth);
	if (!IsValid(Stain))
	{
		return;
	}
	// The stain is not drawn when it is smaller than this share of the screen.
	constexpr float SmallestOnScreen = 0.002f;
	Stain->SetFadeScreenSize(SmallestOnScreen);
	// Do not destroy the owner: for a stain on the world it is the world settings actor, which the default would destroy.
	Stain->SetFadeOut(StainLife, StainFade, /*DestroyOwnerAfterFade=*/false);
	if (IsValid(Stains))
	{
		Stains->Add(Stain);
	}
}
