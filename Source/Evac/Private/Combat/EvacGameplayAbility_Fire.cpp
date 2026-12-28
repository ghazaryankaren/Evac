#include "Combat/EvacGameplayAbility_Fire.h"

#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitInputRelease.h"
#include "AbilitySystemComponent.h"
#include "AI/EvacAIDefinition.h"
#include "Animation/AnimMontage.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacAimComponent.h"
#include "Combat/EvacBodyParts.h"
#include "Combat/EvacDamageLibrary.h"
#include "Combat/EvacFirearm.h"
#include "Combat/EvacGameplayCueNotify_Shot.h"
#include "Combat/EvacShotRules.h"
#include "Combat/EvacShotTrace.h"
#include "Combat/EvacStrike.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "Evac.h"
#include "EvacGameplayTags.h"
#include "GameFramework/Controller.h"
#include "HAL/IConsoleManager.h"
#include "Perception/AISense_Hearing.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Vehicle/EvacVehicle.h"
#include "Vehicle/EvacVehicleSeatsComponent.h"

#if !UE_BUILD_SHIPPING
namespace
{
	TAutoConsoleVariable<int32> CVarEvacFakeHits(TEXT("Evac.Debug.FakeHits"), 0,
		TEXT("1: the shooter's machine reports every shot as a hit on the nearest living character of another team, ")
			TEXT("whatever its trace met (through a wall, behind its back). The server's check must refuse such hits."),
		ECVF_Cheat);

	/** Considers only living characters. Null if there are none. */
	AEvacCharacter* FindNearestEnemy(UWorld* World, const AEvacCharacter* Shooter, const FVector& From)
	{
		if (!IsValid(World) || !IsValid(Shooter))
		{
			return nullptr;
		}
		AEvacCharacter* Nearest = nullptr;
		for (TActorIterator<AEvacCharacter> It(World); It; ++It)
		{
			const bool bEnemy = *It != Shooter && !It->IsDead() && It->GetTeam() != Shooter->GetTeam();
			const double Distance = FVector::DistSquared(It->GetActorLocation(), From);
			if (bEnemy && (!IsValid(Nearest) || Distance < FVector::DistSquared(Nearest->GetActorLocation(), From)))
			{
				Nearest = *It;
			}
		}
		return Nearest;
	}
}
#endif

UEvacGameplayAbility_Fire::UEvacGameplayAbility_Fire()
{
	SetAssetTags(FGameplayTagContainer(UE::Evac::GameplayTags::Ability_Fire));
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Reloading);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Interacting);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_FinishingInteraction);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Dodging);
	ActivationBlockedTags.AddTag(UE::Evac::GameplayTags::State_Throwing);
}

bool UEvacGameplayAbility_Fire::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	// A gun raised at a wall cannot fire. Only the player's own machine checks this: the server sees the body slightly in the
	// past, and an AI must never lose its shot this way.
	const AEvacCharacter* Shooter = GetEvacCharacter(ActorInfo);
	const bool bOwnPlayer = IsValid(Shooter) && Shooter->IsLocallyControlled() && Shooter->IsPlayerControlled();
	if (bOwnPlayer && Shooter->IsGunBlocked())
	{
		return false;
	}
	const UEvacWeaponDefinition* InHand = UE::Evac::Firearm::GetFirearmInHand(ActorInfo);
	return IsValid(InHand) && IsValid(InHand->FireMontage);
}

void UEvacGameplayAbility_Fire::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	const AEvacCharacter* Character = GetEvacCharacter(ActorInfo);
	const UEvacEquipmentComponent* Equipment = IsValid(Character) ? Character->GetEquipment() : nullptr;
	Weapon = IsValid(Equipment) ? Equipment->GetActiveWeapon() : nullptr;
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!CommitOrCancel(IsValid(Weapon) && IsValid(ASC), Handle, ActorInfo, ActivationInfo))
	{
		return;
	}

	// Both machines listen for the hits: this is where the server gets the shooter's reports.
	ShotDataHandle =
		ASC->AbilityTargetDataSetDelegate(Handle, ActivationInfo.GetActivationPredictionKey())
			.AddUObject(this, &UEvacGameplayAbility_Fire::OnShotData);

	bTriggerHeld = true;
	UAbilityTask_WaitInputRelease* Release = UAbilityTask_WaitInputRelease::WaitInputRelease(this, /*bTestAlreadyReleased=*/true);
	Release->OnRelease.AddDynamic(this, &UEvacGameplayAbility_Fire::OnTriggerReleased);
	Release->ReadyForActivation();

	if (IsLocallyControlled())
	{
		ShotDueTime = GetWorld()->GetTimeSeconds();
		FireLocalShot();
	}
}

void UEvacGameplayAbility_Fire::FireLocalShot()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	UWorld* World = GetWorld();
	AEvacCharacter* Character = GetEvacCharacterFromActorInfo();
	if (!IsValid(ASC) || !IsValid(Character) || !IsValid(Weapon))
	{
		return;
	}

	if (Character->GetEquipment()->GetMagazineInHand() < 1)
	{
		// Empty magazine: play the click, then the reload starts automatically.
		if (IsValid(Weapon->DryFireMontage))
		{
			ASC->PlayMontage(this, CurrentActivationInfo, Weapon->DryFireMontage, 1.f);
		}
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
		ASC->TryActivateAbilitiesByTag(FGameplayTagContainer(UE::Evac::GameplayTags::Ability_Reload));
		return;
	}

	FVector Start;
	FVector ViewDirection;
	GetAimLine(Start, ViewDirection);
	// The same cone the crosshair shows: stance, speed and the burst so far.
	const FVector ShotDirection = FMath::VRandCone(ViewDirection, FMath::DegreesToRadians(Character->GetShotSpread()));
	if (AEvacSurvivorCharacter* Survivor = GetEvacSurvivorFromActorInfo(); IsValid(Survivor))
	{
		Survivor->GetAim()->NoteShotFired();
	}

	FGameplayAbilityTargetDataHandle Data;
	const int32 Pellets = FEvacShotRules::GetPelletsToCount(FEvacShotRules::MaxPellets, Weapon->Pellets);
	for (int32 Pellet = 0; Pellet < Pellets; ++Pellet)
	{
		const FVector Direction = FMath::VRandCone(ShotDirection, FMath::DegreesToRadians(Weapon->GetPelletCone()));
		Data.Add(new FGameplayAbilityTargetData_SingleTargetHit(TracePellet(World, Start, Direction)));
	}
	OnShotData(Data, FGameplayTag());
	if (!IsActive())
	{
		// The effects of the shot have ended the ability.
		return;
	}

	// Schedules the next shot while the trigger is held.
	const float NextShotDelay = FEvacShotRules::ScheduleNextShot(ShotDueTime, World->GetTimeSeconds(), Weapon->FireInterval);
	UAbilityTask_WaitDelay* Next = UAbilityTask_WaitDelay::WaitDelay(this, NextShotDelay);
	Next->OnFinish.AddDynamic(this, &UEvacGameplayAbility_Fire::OnNextShot);
	Next->ReadyForActivation();
}

void UEvacGameplayAbility_Fire::GetAimLine(FVector& OutStart, FVector& OutDirection) const
{
	const AEvacCharacter* Character = GetEvacCharacterFromActorInfo();
	// Aim through the camera, so that the shot goes where the crosshair is.
	FVector ViewLocation;
	FRotator ViewRotation;
	if (const AController* Controller = Character->GetController())
	{
		Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
	}
	else
	{
		Character->GetActorEyesViewPoint(ViewLocation, ViewRotation);
	}
	OutDirection = ViewRotation.Vector();
	// Start level with the shooter, so that nothing between the camera and the shooter's back can stop the shot.
	const float Along = FVector::DotProduct(Character->GetActorLocation() - ViewLocation, OutDirection);
	OutStart = ViewLocation + OutDirection * FMath::Max(Along, 0.f);
}

FHitResult UEvacGameplayAbility_Fire::TracePellet(UWorld* World, const FVector& Start, const FVector& Direction) const
{
	if (!IsValid(World))
	{
		return FHitResult();
	}
	const AEvacCharacter* Character = GetEvacCharacterFromActorInfo();
	const FVector End = Start + Direction * Weapon->Range;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacShot), /*bInTraceComplex=*/false, Character);
	// The shooter's own vehicle never stops its shots.
	Params.AddIgnoredActor(Character->GetCurrentVehicle());
	FHitResult Hit;
	if (!FEvacShotTrace::FindStop(World, Hit, Start, End, FEvacShotTrace::GetShotObjects(), Params))
	{
		// A miss still returns where the shot went, for the server's check and for the tracer.
		Hit = FHitResult(nullptr, nullptr, End, -Direction);
		Hit.TraceStart = Start;
		Hit.TraceEnd = End;
	}
	else if (const AEvacCharacter* Body = Cast<AEvacCharacter>(Hit.GetActor()))
	{
		// The body part as the shooter sees it, for the damage. The server verifies it.
		Hit.BoneName = FEvacBodyParts::GetBone(FEvacBodyParts::Find(Body, Start, Direction));
	}

#if !UE_BUILD_SHIPPING
	if (CVarEvacFakeHits.GetValueOnGameThread() > 0)
	{
		// Report the nearest enemy, no matter what the trace hit.
		if (AEvacCharacter* Fake = FindNearestEnemy(World, Character, Start))
		{
			Hit = FHitResult(Fake, nullptr, Fake->GetActorLocation(), -Direction);
			Hit.TraceStart = Start;
			Hit.TraceEnd = Fake->GetActorLocation();
		}
	}
#endif
	return Hit;
}

void UEvacGameplayAbility_Fire::OnShotData(const FGameplayAbilityTargetDataHandle& Data, const FGameplayTag ApplicationTag)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(UEvacGameplayAbility_Fire::OnShotData);
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	AEvacCharacter* Character = GetEvacCharacterFromActorInfo();
	UEvacEquipmentComponent* Equipment = IsValid(Character) ? Character->GetEquipment() : nullptr;
	if (!IsValid(ASC) || !IsValid(Equipment) || !IsValid(Weapon))
	{
		return;
	}
	// On the shooter's machine this opens a new prediction key for the shot; on the server it uses the key the report came with.
	const FScopedPredictionWindow ShotWindow(ASC);
	const FGameplayAbilityTargetDataHandle LocalData = Data;
	const bool bServer = HasAuthority(&CurrentActivationInfo);
	if (IsLocallyControlled() && !bServer)
	{
		ASC->CallServerSetReplicatedTargetData(CurrentSpecHandle, CurrentActivationInfo.GetActivationPredictionKey(), LocalData,
			ApplicationTag, ASC->ScopedPredictionKey);
	}

	TArray<const FHitResult*, TInlineAllocator<FEvacShotRules::MaxPellets>> Hits;
	const int32 Pellets = FEvacShotRules::GetPelletsToCount(LocalData.Num(), Weapon->Pellets);
	for (int32 Pellet = 0; Pellet < Pellets; ++Pellet)
	{
		const FGameplayAbilityTargetData* Report = LocalData.Get(Pellet);
		const FHitResult* Hit = Report != nullptr ? Report->GetHitResult() : nullptr;
		if (Hit != nullptr)
		{
			Hits.Add(Hit);
		}
	}

	// The server's own clock and magazine have the final say: a shot that comes too soon or without a round does nothing.
	if ((!bServer || TakeServerShot()) && Equipment->SpendRound(ASC->ScopedPredictionKey))
	{
		ASC->PlayMontage(this, CurrentActivationInfo, Weapon->FireMontage, 1.f);
		// Muzzle flash, tracer and impact: predicted on the shooter's machine, sent to the others by the server.
		if (Hits.Num() > 0)
		{
			ASC->ExecuteGameplayCue(UE::Evac::GameplayTags::GameplayCue_Weapon_Fire,
				UEvacGameplayCueNotify_Shot::MakeParameters(Character, Hits));
		}
		if (bServer && !ResolveShot(Hits))
		{
			return;
		}
	}
	else if (bServer)
	{
		Equipment->RefuseShot(ASC->ScopedPredictionKey);
	}
	ASC->ConsumeClientReplicatedTargetData(CurrentSpecHandle, CurrentActivationInfo.GetActivationPredictionKey());
}

bool UEvacGameplayAbility_Fire::ResolveShot(const TConstArrayView<const FHitResult*> Hits)
{
	AEvacCharacter* Character = GetEvacCharacterFromActorInfo();
	// Let enemies hear the shot. AI perception exists only on the server.
	UAISense_Hearing::ReportNoiseEvent(GetWorld(), Character->GetActorLocation(), /*Loudness=*/1.f, Character,
		/*MaxRange=*/0.f, NAME_None);
	const bool bHit = HurtIfPlausible(Hits);
	if (AEvacSurvivorCharacter* Survivor = GetEvacSurvivorFromActorInfo(); IsValid(Survivor))
	{
		// No matter how many pellets, it counts as one shot for accuracy, and as a hit if any pellet hit.
		Survivor->RecordShot(bHit);
	}
	return IsActive();
}

bool UEvacGameplayAbility_Fire::HurtIfPlausible(const TConstArrayView<const FHitResult*> Hits)
{
	// Pellets that hit the same body are merged into one hit: one push and one hit reaction, and an enemy that had not noticed
	// anyone takes all of them as the first hit. Exists only on the stack during this call.
	struct FBlow
	{
		AEvacCharacter* Target = nullptr;
		float Damage = 0.f;
		const FHitResult* Hit = nullptr;
	};
	// A single shot rarely hits more bodies than this.
	constexpr int32 UsualBlows = 4;
	TArray<FBlow, TInlineAllocator<UsualBlows>> Blows;
	for (const FHitResult* Hit : Hits)
	{
		AEvacCharacter* Target = nullptr;
		const float Damage = GetPlausibleDamage(*Hit, Target);
		if (!IsValid(Target))
		{
			StrikeThing(*Hit);
		}
		if (Damage <= 0.f || !IsValid(Target))
		{
			continue;
		}
		FBlow* Blow = Blows.FindByPredicate([Target](const FBlow& Other)
		{
			return Other.Target == Target;
		});
		if (Blow == nullptr)
		{
			Blow = &Blows.AddDefaulted_GetRef();
			Blow->Target = Target;
			Blow->Hit = Hit;
		}
		Blow->Damage += Damage;
	}
	AEvacCharacter* Character = GetEvacCharacterFromActorInfo();
	bool bHitEnemy = false;
	for (const FBlow& Blow : Blows)
	{
		if (!IsActive())
		{
			break;
		}
		FHitResult Applied = *Blow.Hit;
		Applied.TraceStart = Character->GetPawnViewLocation();
		const bool bApplied = UEvacDamageLibrary::ApplyDamage(Character, Blow.Target, Blow.Damage, Applied);
		// A hit on a teammate does nothing and does not count for accuracy.
		bHitEnemy |= bApplied && Blow.Target->GetTeam() != Character->GetTeam();
	}
	return bHitEnemy;
}

void UEvacGameplayAbility_Fire::StrikeThing(const FHitResult& Hit) const
{
	// An object this much beyond the weapon's range is still struck.
	constexpr float RangeSlack = 1.1f;
	// A reported hit farther than this outside the object's bounds does not count, cm.
	constexpr float ThingSlack = 50.f;
	const UPrimitiveComponent* Thing = Hit.GetComponent();
	if (!IsValid(Thing))
	{
		return;
	}
	AEvacCharacter* Character = GetEvacCharacterFromActorInfo();
	const bool bInReach = FVector::DistSquared(Hit.ImpactPoint, Character->GetActorLocation()) < FMath::Square(Weapon->Range * RangeSlack);
	// The report names the object and the location. Both must agree with each other and with the aim, or a report could strike
	// anything on the map, such as a barrel far away.
	const bool bAtThing = Thing->Bounds.GetBox().ExpandBy(ThingSlack).IsInsideOrOn(Hit.ImpactPoint);
	if (!bInReach || !bAtThing || !CouldHaveHit(Hit.ImpactPoint, { Hit.GetActor() }))
	{
		UE_LOG(LogEvac, Verbose, TEXT("%s: the server refuses a hit on %s at %s"), *Character->GetName(), *GetNameSafe(Hit.GetActor()),
			*Hit.ImpactPoint.ToCompactString());
		return;
	}
	FEvacStrike::FBullet Bullet;
	// Each pellet of a shotgun carries about twice its even share of a bullet's momentum.
	Bullet.Momentum = FEvacStrike::RifleMomentum / FMath::Max(1, Weapon->Pellets / 2);
	Bullet.Damage = Weapon->FireDamage;
	Bullet.By = Character;
	FEvacStrike::Strike(Hit, Hit.ImpactPoint - Character->GetShotOrigin(), Bullet);
}

float UEvacGameplayAbility_Fire::GetPlausibleDamage(const FHitResult& InHit, AEvacCharacter*& OutTarget) const
{
	OutTarget = nullptr;
	AEvacCharacter* Target = Cast<AEvacCharacter>(InHit.GetActor());
	// A hit on a vehicle reaches the occupant nearest to it, reduced by the cab.
	float DamageMultiplier = 1.f;
	if (const AEvacVehicle* Vehicle = Cast<AEvacVehicle>(InHit.GetActor()))
	{
		Target = Vehicle->GetSeats()->GetOccupantHitAt(InHit.ImpactPoint, DamageMultiplier);
	}
	else if (IsValid(Target))
	{
		const EEvacBodyPart Reported = FEvacBodyParts::GetPart(InHit.BoneName);
		DamageMultiplier = Weapon->BodyParts.Get(FEvacBodyParts::Check(Target, Reported, InHit.ImpactPoint));
	}
	const AEvacCharacter* Character = GetEvacCharacterFromActorInfo();
	if (!IsValid(Character) || !IsValid(Target))
	{
		return 0.f;
	}
	if (Target == Character || Target->IsDead())
	{
		return 0.f;
	}
	// The report names the body and the location of the hit. The location must be within the aim and close to that body or its
	// vehicle, or a report could name anyone on the map.
	const bool bAtTarget = FEvacShotRules::IsAtTarget(InHit.GetActor()->GetActorLocation(), InHit.ImpactPoint);
	if (!bAtTarget || !CouldHaveHit(InHit.ImpactPoint, { Target, InHit.GetActor() }))
	{
		UE_LOG(LogEvac, Log, TEXT("%s: the server refuses a hit on %s with %s at %s: away from it, out of reach, off the aim or behind a wall"),
			*Character->GetName(), *Target->GetName(), *Weapon->GetName(), *InHit.ImpactPoint.ToCompactString());
		return 0.f;
	}
	if (const UEvacAIDefinition* AI = Character->GetAIDefinition())
	{
		DamageMultiplier *= AI->DamageMultiplier;
	}
	OutTarget = Target;
	return Weapon->FireDamage * DamageMultiplier;
}

bool UEvacGameplayAbility_Fire::CouldHaveHit(const FVector& Place, const TConstArrayView<const AActor*> Passed) const
{
	// The aim and the line have to fit the same moment. Taken from two of them, they would let a shot around a corner through.
	const FEvacAimHistory::FSample Now = FEvacAimHistory::MakeSample(GetEvacCharacterFromActorInfo());
	if (IsOnAim(Now, Place) && HasClearLine(Now, Place, Passed))
	{
		return true;
	}
	const AEvacSurvivorCharacter* Survivor = GetEvacSurvivorFromActorInfo();
	if (!IsValid(Survivor))
	{
		return false;
	}
	for (const FEvacAimHistory::FSample& Past : Survivor->GetAim()->GetPastAims())
	{
		if (IsOnAim(Past, Place) && HasClearLine(Past, Place, Passed))
		{
			return true;
		}
	}
	return false;
}

bool UEvacGameplayAbility_Fire::IsOnAim(const FEvacAimHistory::FSample& Aim, const FVector& HitLocation) const
{
	const float WidestCone = FMath::Max(Weapon->HipSpread, Weapon->MaxSpread) + Weapon->GetPelletCone();
	return FEvacShotRules::IsHitPlausible(Aim.Eye, Aim.Direction, HitLocation, Weapon->Range, WidestCone + Weapon->AimTolerance);
}

bool UEvacGameplayAbility_Fire::HasClearLine(const FEvacAimHistory::FSample& Aim, const FVector& Place,
	const TConstArrayView<const AActor*> Passed) const
{
	const UWorld* World = GetWorld();
	const AEvacCharacter* Character = GetEvacCharacterFromActorInfo();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacShotCheck), /*bInTraceComplex=*/false, Character);
	Params.AddIgnoredActor(Character->GetCurrentVehicle());
	for (const AActor* Through : Passed)
	{
		Params.AddIgnoredActor(Through);
	}
	// A wall that the shooter's machine did not know about stops the shot. A door does not: a swinging door stands at a different angle on
	// each machine, and the shooter's own trace has already stopped at it.
	const FCollisionObjectQueryParams Walls(ECC_WorldStatic);
	FHitResult Wall;
	if (!FEvacShotTrace::FindStop(World, Wall, Aim.Eye, Place, Walls, Params))
	{
		return true;
	}
	// The shot comes from the camera, over the right shoulder, so it can clear a corner on the left that hides the target from the eyes. So
	// a clear line from the shoulder counts too, as long as the eyes can see the shoulder.
	return !FEvacShotTrace::FindStop(World, Wall, Aim.Eye, Aim.Shoulder, Walls, Params)
		&& !FEvacShotTrace::FindStop(World, Wall, Aim.Shoulder, Place, Walls, Params);
}

bool UEvacGameplayAbility_Fire::TakeServerShot()
{
	const double Now = GetWorld()->GetTimeSeconds();
	const float Since = static_cast<float>(Now - LastServerShotTime);
	LastServerShotTime = Now;
	const float MaxBudget = FEvacShotRules::GetMaxShotBudget(Weapon->FireInterval);
	if (FEvacShotRules::TakeShot(ServerShotBudget, Since, Weapon->FireInterval, MaxBudget))
	{
		return true;
	}
	const AEvacCharacter* Character = GetEvacCharacterFromActorInfo();
	UE_LOG(LogEvac, Log, TEXT("%s: the server refuses a shot with %s, it came too soon after the last one"), *GetNameSafe(Character),
		*Weapon->GetName());
	return false;
}

void UEvacGameplayAbility_Fire::OnTriggerReleased(float TimeHeld)
{
	bTriggerHeld = false;
}

void UEvacGameplayAbility_Fire::OnNextShot()
{
	// For a weapon that is not automatic, the interval only keeps the next press from coming too soon.
	const AEvacCharacter* Character = GetEvacCharacterFromActorInfo();
	const bool bNoRoom = IsValid(Character) && Character->IsGunBlocked() && Character->IsPlayerControlled();
	if (bTriggerHeld && IsValid(Weapon) && Weapon->bAutomatic && !bNoRoom)
	{
		FireLocalShot();
	}
	else
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, /*bReplicateEndAbility=*/true, /*bWasCancelled=*/false);
	}
}

void UEvacGameplayAbility_Fire::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const bool bReplicateEndAbility, const bool bWasCancelled)
{
	if (UAbilitySystemComponent* ASC = ActorInfo != nullptr ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
	{
		ASC->AbilityTargetDataSetDelegate(Handle, ActivationInfo.GetActivationPredictionKey()).Remove(ShotDataHandle);
		ASC->ConsumeClientReplicatedTargetData(Handle, ActivationInfo.GetActivationPredictionKey());
	}
	ShotDataHandle.Reset();
	bTriggerHeld = false;
	Weapon = nullptr;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
