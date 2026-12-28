#include "Equipment/EvacEquipmentComponent.h"

#include "Characters/EvacCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Characters/EvacSurvivorLook.h"
#include "Combat/EvacShotRules.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Equipment/EvacWeaponPickup.h"
#include "Evac.h"
#include "GameplayPrediction.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UEvacEquipmentComponent::UEvacEquipmentComponent()
{
	SetIsReplicatedByDefault(true);
	PrimaryComponentTick.bCanEverTick = false;
}

void UEvacEquipmentComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UEvacEquipmentComponent, Carried);
	// The other player sees the shots, so they do not need the numbers.
	DOREPLIFETIME_CONDITION(UEvacEquipmentComponent, OwnerRounds, COND_OwnerOnly);
}

FEvacInventory UEvacEquipmentComponent::GetInventory() const
{
	FEvacInventory Now = Inventory;
	for (const FEvacShotInFlight& Shot : ShotsInFlight)
	{
		const int32 Place = FEvacInventoryRules::FindWeapon(Now, Shot.Weapon.Get());
		if (FEvacInventory::IsPlace(Place))
		{
			Now.Magazines[Place] = FMath::Max(0, Now.Magazines[Place] - 1);
		}
	}
	return Now;
}

bool UEvacEquipmentComponent::HasAnyWeapon() const
{
	for (int32 Place = 0; Place < FEvacInventory::NumPlaces; ++Place)
	{
		if (IsValid(Inventory.GetWeapon(Place)))
		{
			return true;
		}
	}
	return false;
}

int32 UEvacEquipmentComponent::GetMagazineAt(int32 Place) const
{
	return FEvacInventory::IsPlace(Place) ? GetInventory().Magazines[Place] : 0;
}

int32 UEvacEquipmentComponent::GetSpareRounds(EEvacAmmoType Type) const
{
	return FEvacInventoryRules::GetSpare(GetInventory(), Type);
}

AEvacCharacter* UEvacEquipmentComponent::GetCharacter() const
{
	return CastChecked<AEvacCharacter>(GetOwner());
}

bool UEvacEquipmentComponent::HasUnlimitedSpare() const
{
	// An AI that ran out of ammo would only ruin the fight.
	return GetCharacter()->HasAIDefinition();
}

int32 UEvacEquipmentComponent::GetRoundsToReload() const
{
	int32 Magazine = 0;
	int32 MagazineSize = 0;
	int32 SpareRounds = 0;
	FEvacInventoryRules::ReadHand(GetInventory(), Magazine, MagazineSize, SpareRounds);
	return FEvacShotRules::GetRoundsToReload(Magazine, MagazineSize, SpareRounds, HasUnlimitedSpare());
}

void UEvacEquipmentComponent::ReloadHand()
{
	const int32 Rounds = GetRoundsToReload();
	int32 Magazine = 0;
	int32 MagazineSize = 0;
	int32 SpareRounds = 0;
	FEvacInventoryRules::ReadHand(Inventory, Magazine, MagazineSize, SpareRounds);
	FEvacInventoryRules::StoreHand(Inventory, Magazine + Rounds, HasUnlimitedSpare() ? SpareRounds : SpareRounds - Rounds);
	if (GetOwner()->HasAuthority())
	{
		// Shots right after the reload may bring the magazine back to the number that the owner already had. If the update with the
		// full magazine was lost in between, the owner would not notice any change. Never on the owner's machine: a correction
		// equal to its own value would not trigger OnRep_OwnerRounds.
		++OwnerRounds.Correction;
	}
	WriteOwnerRounds();
	TellRoundsChanged();
}

void UEvacEquipmentComponent::TellRoundsChanged() const
{
	UE_LOG(LogEvac, VeryVerbose, TEXT("Event: OnRoundsChanged %s %d"), *GetNameSafe(GetOwner()), GetMagazineInHand());
	OnRoundsChanged.Broadcast();
}

bool UEvacEquipmentComponent::SpendRound(const FPredictionKey& ShotKey)
{
	if (GetMagazineInHand() < 1)
	{
		return false;
	}
	if (GetOwner()->HasAuthority())
	{
		--Inventory.Magazines[Inventory.Active];
		OwnerRounds.LastShot = ShotKey.Current;
		WriteOwnerRounds();
		TellRoundsChanged();
		return true;
	}
	ShotsInFlight.Add({ GetActiveWeapon(), ShotKey.Current });
	// Covers a shot that the server received but never processed, because its ability had already ended there. The server's
	// numbers would never include it.
	FPredictionKey Key = ShotKey;
	Key.NewRejectOrCaughtUpDelegate(FPredictionKeyEvent::CreateUObject(this, &UEvacEquipmentComponent::OnShotAnswered, ShotKey.Current));
	TellRoundsChanged();
	return true;
}

void UEvacEquipmentComponent::RefuseShot(const FPredictionKey& ShotKey)
{
	OwnerRounds.LastShot = ShotKey.Current;
	CorrectOwner();
}

void UEvacEquipmentComponent::OnShotAnswered(const int16 ShotKey)
{
	const int32 Index = ShotsInFlight.IndexOfByPredicate([ShotKey](const FEvacShotInFlight& Shot)
	{
		return Shot.PredictionKey == ShotKey;
	});
	if (Index == INDEX_NONE)
	{
		// The server's numbers already include it.
		return;
	}
	if (bAwaitingAnswer)
	{
		// The server's numbers are waiting for the answer to a request, and the shot is dropped together with them.
		ShotsInFlight[Index].bAnswered = true;
	}
	else
	{
		ShotsInFlight.RemoveAt(Index);
		TellRoundsChanged();
	}
}

void UEvacEquipmentComponent::ForgetAnsweredShots()
{
	ShotsInFlight.RemoveAll([LastShot = OwnerRounds.LastShot](const FEvacShotInFlight& Shot)
	{
		return Shot.bAnswered || FEvacFollowRules::IsShotCounted(Shot.PredictionKey, LastShot);
	});
}

void UEvacEquipmentComponent::WriteOwnerRounds()
{
	if (!GetOwner()->HasAuthority())
	{
		return;
	}
	for (int32 Place = 0; Place < FEvacInventory::NumPlaces; ++Place)
	{
		OwnerRounds.Magazines[Place] = static_cast<int16>(Inventory.Magazines[Place]);
	}
	for (int32 Type = 0; Type < FEvacInventory::NumAmmoTypes; ++Type)
	{
		OwnerRounds.Spare[Type] = static_cast<int16>(Inventory.Spare[Type]);
	}
}

void UEvacEquipmentComponent::Commit(const FEvacInventory& New)
{
	AActor* Owner = GetOwner();
	const UEvacWeaponDefinition* OldInHand = Inventory.GetInHand();
	bool bCarriedChanged = Inventory.Active != New.Active;
	for (int32 Place = 0; Place < FEvacInventory::NumPlaces; ++Place)
	{
		bCarriedChanged |= Inventory.Weapons[Place] != New.Weapons[Place];
	}
	Inventory = New;
	const bool bHandChanged = OldInHand != Inventory.GetInHand();
	if (Owner->HasAuthority())
	{
		for (int32 Place = 0; Place < FEvacInventory::NumPlaces; ++Place)
		{
			Carried.Weapons[Place] = Inventory.Weapons[Place];
		}
		Carried.Active = static_cast<int8>(Inventory.Active);
		Carried.LastActive = static_cast<int8>(Inventory.LastActive);
		WriteOwnerRounds();
		Owner->ForceNetUpdate();
	}
	if (bCarriedChanged)
	{
		RefreshVisuals();
		UE_LOG(LogEvac, Verbose, TEXT("Event: OnInventoryChanged %s, in hand %s"), *Owner->GetName(), *GetNameSafe(Inventory.GetInHand()));
		OnInventoryChanged.Broadcast();
	}
	if (bHandChanged)
	{
		OnActiveWeaponChanged.Broadcast();
	}
	TellRoundsChanged();
}

uint8 UEvacEquipmentComponent::BeginRequest()
{
	LastRequest = FEvacFollowRules::GetNextRequest(bAwaitingAnswer ? LastRequest : OwnerRounds.Answered);
	bAwaitingAnswer = true;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(AnswerTimerHandle, this, &UEvacEquipmentComponent::StopWaiting,
			FEvacFollowRules::AnswerTimeout, /*InbLoop=*/false);
	}
	return LastRequest;
}

void UEvacEquipmentComponent::StopWaiting()
{
	if (!ShotsInFlight.IsEmpty())
	{
		ShotsInFlight.Reset();
		TellRoundsChanged();
	}
	if (bAwaitingAnswer)
	{
		UE_LOG(LogEvac, Log, TEXT("%s: no answer to the equipment request %d (the last one was to %d), the server's word counts"),
			*GetNameSafe(GetOwner()), static_cast<int32>(LastRequest), static_cast<int32>(OwnerRounds.Answered));
		FollowServer(/*bAnyway=*/true);
	}
}

void UEvacEquipmentComponent::CorrectOwner()
{
	if (GetOwner()->HasAuthority())
	{
		++OwnerRounds.Correction;
		UE_LOG(LogEvac, Warning, TEXT("%s: the server refused a shot or a reload of %s the owner had counted, its numbers go to the owner"),
			*GetOwner()->GetName(), *GetNameSafe(GetActiveWeapon()));
		GetOwner()->ForceNetUpdate();
	}
}

uint8 FEvacFollowRules::GetNextRequest(const uint8 Last)
{
	return static_cast<uint8>(Last + 1);
}

bool FEvacFollowRules::IsShotCounted(const int16 ShotKey, const int16 LastShot)
{
	if (LastShot <= 0)
	{
		// The server has not processed any shot yet.
		return false;
	}
	// Keys run from 1 to the largest value of their type and start over. The owner never uses up nearly half of them between two
	// shots, so the shorter way around tells which of the two came first.
	constexpr int32 NumKeys = TNumericLimits<int16>::Max();
	const int32 ShotsBefore = (LastShot - ShotKey + NumKeys) % NumKeys;
	return ShotsBefore < NumKeys / 2;
}

TOptional<EEvacFollow> FEvacFollowRules::Choose(const TOptional<uint8>& AwaitedRequest, const FEvacInventory& Own,
	const FEvacCarriedWeapons& Carried, const FEvacCarriedRounds& Rounds, const FEvacCarriedRounds& Followed)
{
	if (AwaitedRequest.IsSet())
	{
		// Until the answer arrives, the server's state is older than what the player has already done here, whatever it holds.
		// The answer is taken as a whole.
		if (Rounds.Answered != AwaitedRequest.GetValue())
		{
			return {};
		}
		return EEvacFollow::Everything;
	}
	const bool bCorrected = Rounds.Correction != Followed.Correction;
	bool bOtherHands = Own.Active != Carried.Active || Own.LastActive != Carried.LastActive;
	for (int32 Place = 0; Place < FEvacInventory::NumPlaces; ++Place)
	{
		bOtherHands |= Own.Weapons[Place] != Carried.Weapons[Place];
	}
	if (bCorrected || bOtherHands)
	{
		return EEvacFollow::Everything;
	}
	return EEvacFollow::Changed;
}

FEvacInventory FEvacFollowRules::Follow(const FEvacInventory& Own, const FEvacCarriedWeapons& Carried, const FEvacCarriedRounds& Rounds,
	const FEvacCarriedRounds& Followed, const EEvacFollow How)
{
	FEvacInventory New = Own;
	const bool bEverything = How == EEvacFollow::Everything;
	for (int32 Place = 0; Place < FEvacInventory::NumPlaces; ++Place)
	{
		New.Weapons[Place] = Carried.Weapons[Place];
		// If the weapons are the same, take only what changed on the server. The other numbers may be ahead of it here, for
		// example right after a reload.
		if (bEverything || Rounds.Magazines[Place] != Followed.Magazines[Place])
		{
			New.Magazines[Place] = Rounds.Magazines[Place];
		}
	}
	for (int32 Type = 0; Type < FEvacInventory::NumAmmoTypes; ++Type)
	{
		if (bEverything || Rounds.Spare[Type] != Followed.Spare[Type])
		{
			New.Spare[Type] = Rounds.Spare[Type];
		}
	}
	New.Active = Carried.Active;
	New.LastActive = Carried.LastActive;
	return New;
}

void UEvacEquipmentComponent::FollowServer(const bool bAnyway)
{
	TOptional<uint8> AwaitedRequest;
	if (bAwaitingAnswer)
	{
		AwaitedRequest = LastRequest;
	}
	// If no answer is coming, take the state as is, whether or not it is older than the request.
	const TOptional<EEvacFollow> How = bAnyway
		? TOptional<EEvacFollow>(EEvacFollow::Everything)
		: FEvacFollowRules::Choose(AwaitedRequest, Inventory, Carried, OwnerRounds, FollowedRounds);
	if (!How.IsSet())
	{
		return;
	}
	bAwaitingAnswer = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AnswerTimerHandle);
	}
	const FEvacInventory New = FEvacFollowRules::Follow(Inventory, Carried, OwnerRounds, FollowedRounds, How.GetValue());
	FollowedRounds = OwnerRounds;
	ForgetAnsweredShots();
	Commit(New);
}

bool UEvacEquipmentComponent::IsArmed() const
{
	return IsValid(GetActiveWeapon());
}

bool UEvacEquipmentComponent::IsArmedWith(const EEvacWeaponSlot Slot) const
{
	return IsValid(GetActiveWeapon()) && GetActiveWeapon()->Slot == Slot;
}

bool UEvacEquipmentComponent::AreHandsFree() const
{
	return GetCharacter()->HasFreeHands() && !GetCharacter()->IsGettingUp();
}

bool UEvacEquipmentComponent::CanArmPlace(const int32 Place) const
{
	return IsValid(Inventory.GetWeapon(Place)) && AreHandsFree();
}

bool UEvacEquipmentComponent::CanRequestPlace(const int32 Place) const
{
	return FEvacInventoryRules::CanPress(Inventory, Place, AreHandsFree());
}

void UEvacEquipmentComponent::SetActivePlace(const int32 Place)
{
	FEvacInventory New = Inventory;
	FEvacInventoryRules::SetActive(New, Place);
	if (New.Active != Inventory.Active)
	{
		Commit(New);
	}
}

void UEvacEquipmentComponent::RequestPlace(const int32 Place)
{
	if (!CanRequestPlace(Place))
	{
		return;
	}
	const int32 Wanted = Place == Inventory.Active ? INDEX_NONE : Place;
	// The owner sees the switch at once, and the server validates it and replicates it to the others. Switch first and send the
	// request second: the switch ends the burst or the reload, and the server must hear of that while the old weapon is still in
	// hand.
	SetActivePlace(Wanted);
	if (!GetOwner()->HasAuthority())
	{
		ServerSelectPlace(BeginRequest(), static_cast<int8>(Wanted));
	}
}

void UEvacEquipmentComponent::ServerSelectPlace_Implementation(uint8 RequestNumber, int8 Place)
{
	if (Place == INDEX_NONE || CanArmPlace(Place))
	{
		SetActivePlace(Place);
	}
	else
	{
		UE_LOG(LogEvac, Log, TEXT("%s: the server refuses to draw the weapon of place %d"), *GetNameSafe(GetOwner()),
			static_cast<int32>(Place));
	}
	// Refused or not, this is the answer: the owner takes the server's state along with it.
	OwnerRounds.Answered = RequestNumber;
	GetOwner()->ForceNetUpdate();
}

void UEvacEquipmentComponent::RequestWeapon(const EEvacWeaponSlot Slot)
{
	RequestPlace(IsArmedWith(Slot) ? Inventory.Active : FEvacInventoryRules::FindKind(Inventory, Slot));
}

void UEvacEquipmentComponent::RequestNextPlace(const int32 Step)
{
	RequestPlace(FEvacInventoryRules::FindNextPlace(Inventory, Step));
}

void UEvacEquipmentComponent::Holster()
{
	if (GetOwner()->HasAuthority())
	{
		SetActivePlace(INDEX_NONE);
	}
}

void UEvacEquipmentComponent::RememberWeaponInHand()
{
	if (IsArmed())
	{
		WeaponToRestore = GetActiveWeapon();
	}
}

void UEvacEquipmentComponent::PutWeaponAway()
{
	if (GetOwner()->HasAuthority())
	{
		RememberWeaponInHand();
		Holster();
	}
}

void UEvacEquipmentComponent::RestoreWeaponInHand()
{
	const AEvacCharacter* Character = GetCharacter();
	if (!Character->HasAuthority() || !IsValid(WeaponToRestore) || Character->IsDead() || Character->IsInVehicle())
	{
		return;
	}
	const int32 Place = FindPlace(WeaponToRestore);
	if (Place == INDEX_NONE || IsArmed())
	{
		// The weapon is gone, or the survivor has drawn another one meanwhile.
		WeaponToRestore = nullptr;
		return;
	}
	if (CanArmPlace(Place))
	{
		WeaponToRestore = nullptr;
		RequestPlace(Place);
	}
}

void UEvacEquipmentComponent::TakeWeaponBack()
{
	UWorld* World = GetWorld();
	if (!IsValid(World) || !GetOwner()->HasAuthority() || !IsValid(WeaponToRestore))
	{
		return;
	}
	// Delay between tries, s. The first one waits as well, because the interaction that used the hands is still ending.
	constexpr float RetryInterval = 0.2f;
	const FTimerDelegate RestoreDelegate = FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		RestoreWeaponInHand();
		if (!IsValid(WeaponToRestore) || GetCharacter()->IsDead())
		{
			GetWorld()->GetTimerManager().ClearTimer(WeaponBackTimerHandle);
		}
	});
	World->GetTimerManager().SetTimer(WeaponBackTimerHandle, RestoreDelegate, RetryInterval, /*InbLoop=*/true);
}

void UEvacEquipmentComponent::ArmWith(const UEvacWeaponDefinition* Weapon)
{
	if (!IsValid(Weapon) || !GetOwner()->HasAuthority())
	{
		return;
	}
	// Its own weapon and not just any gun: the bot may take over a survivor who carries others.
	if (FindPlace(Weapon) == INDEX_NONE)
	{
		TakeWeapon(Weapon);
	}
	// The request toggles, so it must not be made for a weapon already in hand.
	if (GetActiveWeapon() != Weapon)
	{
		RequestPlace(FindPlace(Weapon));
	}
}

bool UEvacEquipmentComponent::CanArrange() const
{
	const AEvacCharacter* Character = GetCharacter();
	return !Character->IsDead() && !Character->IsInVehicle() && !Character->IsGettingUp();
}

bool UEvacEquipmentComponent::Take(const UEvacWeaponDefinition* InWeapon, const FEvacWeaponRounds& InRounds, const bool bInDrawFirearm,
	const UEvacWeaponDefinition*& OutDisplaced, int32& OutSpareLeft)
{
	OutDisplaced = nullptr;
	OutSpareLeft = 0;
	AEvacCharacter* Character = GetCharacter();
	if (!IsValid(InWeapon) || !Character->HasAuthority())
	{
		return false;
	}
	int32 Place = INDEX_NONE;
	if (ChooseHowToTake(InWeapon, Place) == EEvacTake::Refused)
	{
		return false;
	}
	const bool bReplacesInHand = Inventory.Active == Place;
	if (bReplacesInHand)
	{
		// This may interrupt a burst or a reload, so end those first.
		Character->CancelWeaponAbilities();
	}
	const FTransform From = GetWeaponTransform(Place);
	FEvacInventory New = Inventory;
	OutDisplaced = New.GetWeapon(Place);
	const FEvacWeaponRounds DisplacedRounds = FEvacInventoryRules::Remove(New, Place);
	OutSpareLeft = FEvacInventoryRules::Put(New, Place, InWeapon, InRounds);
	const bool bDrawsNew = bInDrawFirearm && !IsValid(New.GetInHand()) && InWeapon->IsFirearm() && AreHandsFree();
	if (bReplacesInHand || bDrawsNew)
	{
		FEvacInventoryRules::SetActive(New, Place);
	}
	Commit(New);
	if (IsValid(OutDisplaced))
	{
		AEvacWeaponPickup::DropWeapon(GetWorld(), OutDisplaced, From, Character, DisplacedRounds);
		UE_LOG(LogEvac, Log, TEXT("EVAC_DROP %s changed %s (%d rounds, %d of them in the magazine) for %s"), *Character->GetName(),
			*OutDisplaced->GetName(), DisplacedRounds.GetTotal(), DisplacedRounds.Magazine, *InWeapon->GetName());
	}
	return true;
}

const UEvacWeaponDefinition* UEvacEquipmentComponent::TakeWeapon(const UEvacWeaponDefinition* Weapon)
{
	const UEvacWeaponDefinition* Displaced = nullptr;
	const FEvacWeaponRounds Rounds = IsValid(Weapon) ? FEvacInventoryRules::MakeNewRounds(Weapon) : FEvacWeaponRounds();
	// These are a new weapon's own spare rounds, so any left over do not matter.
	int32 SpareLeft = 0;
	Take(Weapon, Rounds, /*bInDrawFirearm=*/false, Displaced, SpareLeft);
	return Displaced;
}

bool UEvacEquipmentComponent::TakeFromFloor(const UEvacWeaponDefinition* InWeapon, const FEvacWeaponRounds& InRounds, int32& OutSpareLeft)
{
	OutSpareLeft = 0;
	int32 Place = INDEX_NONE;
	if (ChooseHowToTake(InWeapon, Place) == EEvacTake::Swap && !CanArrange())
	{
		// The survivor went down while reaching for it, and a downed survivor cannot change the inventory.
		return false;
	}
	const UEvacWeaponDefinition* Displaced = nullptr;
	return Take(InWeapon, InRounds, /*bInDrawFirearm=*/true, Displaced, OutSpareLeft);
}

void UEvacEquipmentComponent::TakeAmmoBox()
{
	if (GetOwner()->HasAuthority())
	{
		FEvacInventory New = Inventory;
		FEvacInventoryRules::AddBox(New);
		Commit(New);
	}
}

int32 UEvacEquipmentComponent::TakeSpareRounds(const UEvacWeaponDefinition* Weapon, const int32 LootRounds)
{
	if (!IsValid(Weapon) || !GetOwner()->HasAuthority())
	{
		return LootRounds;
	}
	FEvacInventory New = Inventory;
	const int32 Left = FEvacInventoryRules::AddSpare(New, Weapon->AmmoType, LootRounds);
	Commit(New);
	return Left;
}

void UEvacEquipmentComponent::DropWeaponsAsLoot(const int32 FirearmRounds)
{
	AActor* Owner = GetOwner();
	if (!Owner->HasAuthority())
	{
		return;
	}
	bool bDropped = false;
	for (int32 Place = 0; Place < FEvacInventory::NumPlaces; ++Place)
	{
		if (const UEvacWeaponDefinition* Weapon = Inventory.GetWeapon(Place))
		{
			AEvacWeaponPickup::DropWeapon(GetWorld(), Weapon, GetWeaponTransform(Place), Owner,
				FEvacInventoryRules::MakeLootRounds(Weapon, FirearmRounds));
			bDropped = true;
		}
	}
	if (bDropped)
	{
		Commit(FEvacInventory());
	}
}

void UEvacEquipmentComponent::RequestDropPlace(const int32 Place)
{
	const UEvacWeaponDefinition* Weapon = Inventory.GetWeapon(Place);
	if (!IsValid(Weapon))
	{
		return;
	}
	if (GetOwner()->HasAuthority())
	{
		DropPlace(Place);
	}
	else
	{
		ServerDropPlace(static_cast<uint8>(Place), Weapon);
	}
}

void UEvacEquipmentComponent::ServerDropPlace_Implementation(uint8 Place, const UEvacWeaponDefinition* Weapon)
{
	if (IsValid(Weapon) && Inventory.GetWeapon(Place) == Weapon)
	{
		DropPlace(Place);
	}
	else
	{
		UE_LOG(LogEvac, Log, TEXT("%s: the server refuses to drop %s, place %d has %s"), *GetNameSafe(GetOwner()), *GetNameSafe(Weapon),
			static_cast<int32>(Place), *GetNameSafe(Inventory.GetWeapon(Place)));
	}
}

bool UEvacEquipmentComponent::DropPlace(const int32 Place)
{
	AEvacCharacter* Character = GetCharacter();
	const UEvacWeaponDefinition* Weapon = Inventory.GetWeapon(Place);
	if (!Character->HasAuthority() || !IsValid(Weapon) || !CanArrange())
	{
		return false;
	}
	if (Place == Inventory.Active)
	{
		// This may interrupt a swing, a burst or a reload, so end those first.
		Character->CancelWeaponAbilities();
	}
	const FTransform From = GetWeaponTransform(Place);
	FEvacInventory New = Inventory;
	const FEvacWeaponRounds Rounds = FEvacInventoryRules::Remove(New, Place);
	Commit(New);
	AEvacWeaponPickup::DropWeapon(GetWorld(), Weapon, From, Character, Rounds);
	UE_LOG(LogEvac, Log, TEXT("EVAC_DROP %s dropped %s (%d rounds, %d of them in the magazine)"), *Character->GetName(),
		*Weapon->GetName(), Rounds.GetTotal(), Rounds.Magazine);
	return true;
}

bool UEvacEquipmentComponent::SwapPlaces(const int32 First, const int32 Second)
{
	const bool bTwoPlaces = First != Second && FEvacInventory::IsPlace(First) && FEvacInventory::IsPlace(Second);
	const bool bAnythingThere = IsValid(Inventory.GetWeapon(First)) || IsValid(Inventory.GetWeapon(Second));
	if (!bTwoPlaces || !bAnythingThere || !CanArrange())
	{
		return false;
	}
	FEvacInventory New = Inventory;
	FEvacInventoryRules::SwapPlaces(New, First, Second);
	Commit(New);
	return true;
}

void UEvacEquipmentComponent::RequestSwapPlaces(const int32 First, const int32 Second)
{
	if (SwapPlaces(First, Second) && !GetOwner()->HasAuthority())
	{
		ServerSwapPlaces(BeginRequest(), static_cast<uint8>(First), static_cast<uint8>(Second));
	}
}

void UEvacEquipmentComponent::ServerSwapPlaces_Implementation(uint8 RequestNumber, uint8 A, uint8 B)
{
	if (!SwapPlaces(A, B))
	{
		UE_LOG(LogEvac, Log, TEXT("%s: the server refuses to swap places %d and %d"), *GetNameSafe(GetOwner()), static_cast<int32>(A),
			static_cast<int32>(B));
	}
	OwnerRounds.Answered = RequestNumber;
	GetOwner()->ForceNetUpdate();
}

FTransform UEvacEquipmentComponent::GetWeaponTransform(const int32 Place) const
{
	const UMeshComponent* Visual = Visuals.IsValidIndex(Place) ? Visuals[Place].Get() : nullptr;
	if (IsValid(Visual))
	{
		return Visual->GetComponentTransform();
	}
	return FTransform(GetOwner()->GetActorRotation(), GetOwner()->GetActorLocation());
}

UMeshComponent* UEvacEquipmentComponent::GetActiveVisual() const
{
	return Visuals.IsValidIndex(Inventory.Active) ? Visuals[Inventory.Active].Get() : nullptr;
}

void UEvacEquipmentComponent::ForEachVisual(TFunctionRef<void(UMeshComponent*)> Do) const
{
	for (UMeshComponent* Visual : Visuals)
	{
		if (IsValid(Visual))
		{
			Do(Visual);
		}
	}
}

const FEvacHolster* UEvacEquipmentComponent::FindHolster(const int32 Place) const
{
	const UEvacSurvivorDefinition* Survivor = GetCharacter()->GetSurvivor();
	const UEvacWeaponDefinition* Weapon = Inventory.GetWeapon(Place);
	if (!IsValid(Weapon) || !IsValid(Survivor))
	{
		return nullptr;
	}
	// The second long gun hangs on the other side of the back, no matter which of the two is in hand.
	const bool bSecondLongGun = Place == FEvacInventory::SecondLongGunPlace;
	const FEvacHolster* Second = bSecondLongGun ? Survivor->SecondHoldHolsters.Find(Weapon->Hold) : nullptr;
	return Second != nullptr ? Second : Survivor->FindHolster(Weapon);
}

UMeshComponent* UEvacEquipmentComponent::PrepareVisual(const int32 Place, const UEvacWeaponDefinition* Weapon)
{
	// Destroy a component that is not shown or is of the wrong type for this mesh: a hidden one may still cast a shadow, see
	// AEvacCharacter::SetHiddenFromCamera.
	TObjectPtr<UMeshComponent>& Visual = Visuals[Place];
	const bool bDrawn = IsValid(Weapon);
	const bool bWantSkeletal = bDrawn && Weapon->HasSkeletalMesh();
	if (IsValid(Visual) && (!bDrawn || Visual->IsA<USkeletalMeshComponent>() != bWantSkeletal))
	{
		Visual->DestroyComponent();
		Visual = nullptr;
	}
	if (!bDrawn)
	{
		return nullptr;
	}
	if (IsValid(Visual))
	{
		FEvacSurvivorLook::SetWeaponMesh(Visual, Weapon);
	}
	else
	{
		Visual = FEvacSurvivorLook::CreateWeaponVisual(GetOwner(), Weapon);
	}
	return Visual;
}

void UEvacEquipmentComponent::RefreshVisuals()
{
	const FEvacSurvivorLook Look = GetCharacter()->GetLook();

	bVisualsChanged = true;
	Visuals.SetNum(FEvacInventory::NumPlaces);
	for (int32 Place = 0; Place < FEvacInventory::NumPlaces; ++Place)
	{
		const UEvacWeaponDefinition* Weapon = Inventory.Weapons[Place];
		const FEvacHolster* Holster = FindHolster(Place);
		const bool bInHand = Place == Inventory.Active;
		// A holstered weapon with no holster on the body is not shown.
		const bool bDrawn = IsValid(Look.VisibleMesh) && (bInHand || Holster != nullptr);
		UMeshComponent* Visual = PrepareVisual(Place, bDrawn ? Weapon : nullptr);
		if (!IsValid(Visual))
		{
			continue;
		}
		if (bInHand)
		{
			Look.AttachWeaponToHand(Visual, Weapon);
		}
		else
		{
			Look.AttachWeaponToHolster(Visual, Weapon, *Holster);
		}
	}
}

void UEvacEquipmentComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AnswerTimerHandle);
		World->GetTimerManager().ClearTimer(WeaponBackTimerHandle);
	}
	for (UMeshComponent* Visual : Visuals)
	{
		if (IsValid(Visual))
		{
			Visual->DestroyComponent();
		}
	}
	Visuals.Reset();
	Super::EndPlay(EndPlayReason);
}
