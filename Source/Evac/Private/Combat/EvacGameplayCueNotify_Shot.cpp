#include "Combat/EvacGameplayCueNotify_Shot.h"

#include "Audio/EvacAudioSettings.h"
#include "Characters/EvacCharacter.h"
#include "Combat/EvacShotEffects.h"
#include "Combat/EvacShotRules.h"
#include "Components/MeshComponent.h"
#include "Engine/World.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "NiagaraSystem.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Sound/SoundBase.h"

bool FEvacPelletsContext::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
	// Serializes only the end points: the shooter is in the cue's own parameters.
	constexpr int32 CountBits = 5;
	static_assert(FEvacShotRules::MaxPellets < (1 << CountBits), "The number of pellets does not fit its bits");
	// Missed to HitWounds, 0 to 3.
	constexpr int32 MetBits = 2;
	uint8 Count = Ar.IsSaving() ? static_cast<uint8>(FMath::Min(Ends.Num(), FEvacShotRules::MaxPellets)) : 0;
	Ar.SerializeBits(&Count, CountBits);
	if (Ar.IsLoading())
	{
		Ends.SetNum(Count);
	}
	for (int32 Index = 0; Index < Count && !Ar.IsError(); ++Index)
	{
		bool bDone = true;
		Ends[Index].Point.NetSerialize(Ar, Map, bDone);
		Ends[Index].Normal.NetSerialize(Ar, Map, bDone);
		Ar.SerializeBits(&Ends[Index].Met, MetBits);
	}
	bOutSuccess = !Ar.IsError();
	return true;
}

float UEvacGameplayCueNotify_Shot::GetWhatItMet(const AActor* Shooter, const FHitResult& Hit)
{
	if (!Hit.bBlockingHit)
	{
		return Missed;
	}
	if (!IsValid(Cast<AEvacCharacter>(Hit.GetActor())))
	{
		return HitWorld;
	}
	return FEvacBlood::ShouldDrawBlood(Shooter, Hit.GetActor()) ? HitWounds : HitCharacter;
}

FGameplayCueParameters UEvacGameplayCueNotify_Shot::MakeParameters(AActor* Shooter, const TConstArrayView<const FHitResult*> Hits)
{
	FGameplayCueParameters Parameters;
	Parameters.Instigator = Shooter;
	Parameters.EffectCauser = Shooter;
	if (Hits.IsEmpty())
	{
		return Parameters;
	}
	const FHitResult& First = *Hits[0];
	Parameters.Location = First.bBlockingHit ? First.ImpactPoint : First.TraceEnd;
	Parameters.Normal = First.bBlockingHit ? First.ImpactNormal : FVector::ZeroVector;
	Parameters.RawMagnitude = GetWhatItMet(Shooter, First);
	if (Hits.Num() > 1)
	{
		FEvacPelletsContext* Pellets = new FEvacPelletsContext();
		for (const FHitResult* Hit : Hits)
		{
			FEvacPelletEnd& End = Pellets->Ends.AddDefaulted_GetRef();
			End.Point = Hit->bBlockingHit ? Hit->ImpactPoint : Hit->TraceEnd;
			End.Normal = Hit->bBlockingHit ? Hit->ImpactNormal : FVector::ZeroVector;
			End.Met = static_cast<uint8>(GetWhatItMet(Shooter, *Hit));
		}
		Parameters.EffectContext = FGameplayEffectContextHandle(Pellets);
	}
	return Parameters;
}

bool UEvacGameplayCueNotify_Shot::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	UWorld* World = IsValid(MyTarget) ? MyTarget->GetWorld() : nullptr;
	if (!IsValid(World) || World->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	const AEvacCharacter* Shooter = Cast<AEvacCharacter>(MyTarget);
	const UEvacEquipmentComponent* Equipment = IsValid(Shooter) ? Shooter->GetEquipment() : nullptr;
	UMeshComponent* Weapon = IsValid(Equipment) ? Equipment->GetActiveVisual() : nullptr;
	const bool bHasMuzzle = IsValid(Weapon) && Weapon->DoesSocketExist(MuzzleSocket);
	const FVector Muzzle = bHasMuzzle ? Weapon->GetSocketLocation(MuzzleSocket) : MyTarget->GetActorLocation();
	TArray<FEvacPelletEnd, TInlineAllocator<FEvacShotRules::MaxPellets>> Ends;
	const FGameplayEffectContext* Context = Parameters.EffectContext.Get();
	if (Context != nullptr && Context->GetScriptStruct() == FEvacPelletsContext::StaticStruct())
	{
		Ends = static_cast<const FEvacPelletsContext*>(Context)->Ends;
	}
	if (Ends.IsEmpty())
	{
		FEvacPelletEnd& Only = Ends.AddDefaulted_GetRef();
		Only.Point = FVector(Parameters.Location);
		Only.Normal = FVector(Parameters.Normal);
		Only.Met = static_cast<uint8>(Parameters.RawMagnitude);
	}
	FVector Middle = FVector::ZeroVector;
	for (const FEvacPelletEnd& End : Ends)
	{
		Middle += FVector(End.Point) / Ends.Num();
	}

	if (bHasMuzzle)
	{
		UE::Evac::ShotEffects::ShowFlash(MuzzleFlash, Weapon, MuzzleSocket, (Middle - Muzzle).GetSafeNormal());
	}
	const UEvacWeaponDefinition* InHand = IsValid(Equipment) ? Equipment->GetActiveWeapon() : nullptr;
	if (IsValid(InHand) && !InHand->ShellEject.GetLocation().IsNearlyZero())
	{
		UE::Evac::ShotEffects::ShowSpentCase(ShellEject, Weapon, InHand->ShellEject);
	}
	ShowPellets(World, MyTarget, Muzzle, Ends);
	PlayWhizbys(World, Shooter, Muzzle, FVector(Ends[0].Point));
	return true;
}

void UEvacGameplayCueNotify_Shot::ShowPellets(UWorld* World, AActor* Shooter, const FVector& Muzzle,
	const TConstArrayView<FEvacPelletEnd> Ends) const
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacGameplayCueNotify_Shot::ShowPellets);
	// Volumes, where 1 is the sound as recorded. A wall is slightly quieter than a body.
	constexpr float BodyVolume = 1.f;
	constexpr float WorldVolume = 0.8f;
	// Range of the random pitch.
	constexpr float LowestPitch = 0.95f;
	constexpr float HighestPitch = 1.05f;

	int32 Bleeding = 0;
	bool bBodySound = false;
	bool bWorldSound = false;
	for (const FEvacPelletEnd& End : Ends)
	{
		const FVector Point = End.Point;
		UE::Evac::ShotEffects::ShowTracer(World, Tracer, Muzzle, Point);
		if (End.Met < HitWorld)
		{
			continue;
		}
		const bool bWounds = End.Met >= HitWounds;
		ShowImpact(World, Shooter, Muzzle, End, /*bBleed=*/bWounds && Bleeding < MaxBleedingPellets);
		Bleeding += bWounds ? 1 : 0;
		// One sound for bodies and one for walls, no matter how many pellets hit: played together, they would just sound like a
		// single louder one.
		const bool bBody = End.Met >= HitCharacter;
		bool& bPlayed = bBody ? bBodySound : bWorldSound;
		const TArray<TObjectPtr<USoundBase>>& ImpactSounds = bBody ? CharacterImpactSounds : WorldImpactSounds;
		USoundBase* Sound = bPlayed ? nullptr : UEvacAudioSettings::PickOne(ImpactSounds);
		if (IsValid(Sound))
		{
			UEvacAudioSettings::PlayAt(World, Sound, Point, bBody ? BodyVolume : WorldVolume,
				FMath::FRandRange(LowestPitch, HighestPitch), UEvacAudioSettings::GetNearAttenuation());
		}
		bPlayed = true;
	}
}

void UEvacGameplayCueNotify_Shot::ShowImpact(UWorld* World, AActor* Shooter, const FVector& Muzzle, const FEvacPelletEnd& End,
	const bool bBleed) const
{
	if (!IsValid(World) || !IsValid(Shooter))
	{
		return;
	}
	const FVector Point = End.Point;
	const FVector Direction = (Point - Muzzle).GetSafeNormal();
	const FVector Normal = FVector(End.Normal).IsNearlyZero() ? -Direction : FVector(End.Normal);
	if (End.Met >= HitWounds && Blood.bEnabled)
	{
		if (bBleed)
		{
			Blood.Spill(World, Shooter, Point, Normal, Direction);
		}
		return;
	}
	UE::Evac::ShotEffects::ShowImpact(World, End.Met >= HitCharacter ? CharacterImpact : WorldImpact, Muzzle, Point, Normal);
}

void UEvacGameplayCueNotify_Shot::PlayWhizbys(UWorld* World, const AActor* Shooter, const FVector& Start, const FVector& End) const
{
	if (!IsValid(World) || WhizbySounds.Num() == 0)
	{
		return;
	}
	const FVector Path = End - Start;
	const double Length = Path.Size();
	if (Length < KINDA_SMALL_NUMBER)
	{
		return;
	}
	constexpr float LowestPitch = 0.9f;
	constexpr float HighestPitch = 1.1f;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Player = It->Get();
		if (!IsValid(Player) || !Player->IsLocalController() || Player->GetPawn() == Shooter)
		{
			continue;
		}
		FVector Eye;
		FRotator Look;
		Player->GetPlayerViewPoint(Eye, Look);
		// Only shots that fly past the head and end well beyond it.
		const double Along = FVector::DotProduct(Eye - Start, Path) / Length;
		if (Along <= 0.0 || Along >= Length - WhizbyDistance)
		{
			continue;
		}
		const FVector Closest = Start + Path / Length * Along;
		if (FVector::Dist(Closest, Eye) < WhizbyDistance)
		{
			UEvacAudioSettings::PlayAt(World, UEvacAudioSettings::PickOne(WhizbySounds), Closest, 1.f,
				FMath::FRandRange(LowestPitch, HighestPitch), UEvacAudioSettings::GetNearAttenuation());
		}
	}
}
