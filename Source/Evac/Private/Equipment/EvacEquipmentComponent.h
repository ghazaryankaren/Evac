#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "Equipment/EvacInventory.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "EvacEquipmentComponent.generated.h"

struct FEvacHolster;
struct FPredictionKey;

class AEvacCharacter;
class UMeshComponent;

/** The part of an inventory that everyone sees. */
USTRUCT()
struct FEvacCarriedWeapons
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<const UEvacWeaponDefinition> Weapons[FEvacInventory::NumPlaces];

	/** INDEX_NONE with empty hands. */
	UPROPERTY()
	int8 Active = INDEX_NONE;

	/** The place whose weapon was in hand last, or still is. */
	UPROPERTY()
	int8 LastActive = INDEX_NONE;
};

/** The part of an inventory that only the owner gets. */
USTRUCT()
struct FEvacCarriedRounds
{
	GENERATED_BODY()

	/** Number of the last request that the server has answered. */
	UPROPERTY()
	uint8 Answered = 0;

	/**
	 * Changes when the server reloads, and when it refuses something that the owner has already applied. The owner then takes all
	 * the numbers from the server.
	 */
	UPROPERTY()
	uint8 Correction = 0;

	/**
	 * Prediction key of the owner's last shot that the server has processed. These numbers include that shot and every one before
	 * it.
	 */
	UPROPERTY()
	int16 LastShot = 0;

	UPROPERTY()
	int16 Magazines[FEvacInventory::NumPlaces] = {};

	UPROPERTY()
	int16 Spare[FEvacInventory::NumAmmoTypes] = {};
};

/** A shot that the owner has fired but the server's numbers do not include yet. */
struct FEvacShotInFlight
{
	/** Not the place, because weapons can change places. No one carries two of the same weapon. */
	TWeakObjectPtr<const UEvacWeaponDefinition> Weapon;

	int16 PredictionKey = 0;

	/** The server has received it, but its numbers are still waiting for the answer to a request. */
	bool bAnswered = false;
};

/** Which numbers the owner's machine takes from an inventory state sent by the server. */
enum class EEvacFollow : uint8
{
	/** Only the numbers that changed on the server since the owner last followed it. */
	Changed,
	/** All the server's numbers. For an answer, a correction, different weapons or a different place in hand. */
	Everything,
};

/** How the owner's machine follows the server's state of its inventory. Plain functions, so that tests can cover every case. */
struct FEvacFollowRules
{
	/**
	 * How long the owner waits for the answer to a request, s. Several round trips, so only a lost request or a lost answer gets
	 * there. After that the server's state is taken as is.
	 */
	static constexpr float AnswerTimeout = 3.f;

	/** Returns the number of the request after Last. Numbers wrap around: 0 follows 255. */
	static uint8 GetNextRequest(const uint8 Last);

	/**
	 * Returns whether the server's numbers include a shot. The server processes the shots in order, so its last one covers every shot
	 * before it, even if the answers arrive in another order.
	 *
	 * @param ShotKey Prediction key of the shot. The keys grow and wrap around: 1 follows 32767.
	 * @param LastShot See FEvacCarriedRounds::LastShot.
	 */
	static bool IsShotCounted(const int16 ShotKey, const int16 LastShot);

	/**
	 * Decides what to take from a state that the server sent. Unset: nothing, because the state is older than one of the owner's
	 * requests that is still waiting for an answer.
	 *
	 * @param AwaitedRequest Number of the owner's last request while it waits for an answer, unset otherwise.
	 * @param Own The inventory on the owner's machine. Its weapons and place in hand are compared with the server's.
	 * @param Followed The rounds that the owner last took from the server.
	 */
	static TOptional<EEvacFollow> Choose(const TOptional<uint8>& AwaitedRequest, const FEvacInventory& Own,
		const FEvacCarriedWeapons& Carried, const FEvacCarriedRounds& Rounds, const FEvacCarriedRounds& Followed);

	/**
	 * Returns the server's weapons and place in hand, with the server's numbers where How says so and Own's numbers elsewhere.
	 * Own does not include shots in flight.
	 */
	static FEvacInventory Follow(const FEvacInventory& Own, const FEvacCarriedWeapons& Carried, const FEvacCarriedRounds& Rounds,
		const FEvacCarriedRounds& Followed, const EEvacFollow How);
};

DECLARE_MULTICAST_DELEGATE(FOnActiveWeaponChangedDelegate);

/**
 * The server owns the inventory. The owner predicts only drawing, holstering and moving weapons, and numbers each of these
 * requests: until the last one is answered, the server's state is outdated and is not applied. The owner's shots also count at
 * once, each until the server's numbers include it.
 *
 * Weapons and the place in hand replicate to everyone, rounds only to the owner. Each machine attaches the meshes to the visible
 * body on its own.
 */
UCLASS()
class UEvacEquipmentComponent final : public UActorComponent
{
	GENERATED_BODY()

public:
	UEvacEquipmentComponent();

	/** The inventory as the player sees it on this machine, including the owner's shots still in flight to the server. */
	FEvacInventory GetInventory() const;

	/** Null for an empty place. Places are numbered from 0. */
	UFUNCTION(BlueprintPure, Category = "Evac|Equipment")
	const UEvacWeaponDefinition* GetWeaponAt(int32 Place) const
	{
		return Inventory.GetWeapon(Place);
	}

	/** Whether it carries any weapon, in hand or not. */
	bool HasAnyWeapon() const;

	/** Known to the server and the owner only. */
	UFUNCTION(BlueprintPure, Category = "Evac|Equipment")
	int32 GetMagazineAt(int32 Place) const;

	/** Known to the server and the owner only. 0 without a firearm in hand. */
	int32 GetMagazineInHand() const
	{
		return GetMagazineAt(Inventory.Active);
	}

	/** Known to the server and the owner only. */
	UFUNCTION(BlueprintPure, Category = "Evac|Equipment")
	int32 GetSpareRounds(EEvacAmmoType Type) const;

	/** Returns the place of exactly this weapon, -1 if it is not carried. */
	int32 FindPlace(const UEvacWeaponDefinition* Weapon) const
	{
		return FEvacInventoryRules::FindWeapon(Inventory, Weapon);
	}

	/** Null with empty hands. */
	UFUNCTION(BlueprintPure, Category = "Evac|Equipment")
	const UEvacWeaponDefinition* GetActiveWeapon() const
	{
		return Inventory.GetInHand();
	}

	/** -1 with empty hands. */
	UFUNCTION(BlueprintPure, Category = "Evac|Equipment")
	int32 GetActivePlace() const
	{
		return Inventory.Active;
	}

	/** In hand, not only carried. */
	bool IsArmed() const;

	bool IsArmedWith(const EEvacWeaponSlot Slot) const;

	/** Whether there is a weapon at that place and the hands are free. */
	bool CanArmPlace(const int32 Place) const;

	/** Whether RequestPlace would do anything now. */
	bool CanRequestPlace(const int32 Place) const;

	/** Local player or server. Holsters the weapon if one of that kind is already in hand. */
	void RequestWeapon(const EEvacWeaponSlot Slot);

	/** Local player or server. Holsters the weapon if it is already in hand. */
	void RequestPlace(const int32 Place);

	/**
	 * Local player only. Draws the next weapon around the circle, forward for a positive Step and backward for a negative one.
	 * Never holsters.
	 */
	void RequestNextPlace(const int32 Step);

	/** Server only. The weapon does not come back by itself. If it should, use PutWeaponAway. */
	void Holster();

	/** Server only. Stores the weapon in hand for RestoreWeaponInHand. With empty hands, keeps the one stored before. */
	void RememberWeaponInHand();

	/** Server only. Holsters the weapon to free both hands until TakeWeaponBack. */
	void PutWeaponAway();

	/** Server only. Draws the weapon that was in hand before a fall or a ride. If the hands are not free, it stays stored. */
	void RestoreWeaponInHand();

	/** Server only. Draws the weapon again once the hands are free, retrying until it works. */
	void TakeWeaponBack();

	/** Server only. Draws the weapon, adding it first if it is not carried yet. Does nothing for null. */
	void ArmWith(const UEvacWeaponDefinition* Weapon);

	/** Returns what picking the weapon up would do now. OutPlace is the place it would go to, INDEX_NONE if refused. */
	EEvacTake ChooseHowToTake(const UEvacWeaponDefinition* InWeapon, int32& OutPlace) const
	{
		return FEvacInventoryRules::ChooseHowToTake(Inventory, InWeapon, OutPlace);
	}

	/**
	 * Server only. Gives a new weapon without drawing it, for enemies and the bot. If every place for its kind is taken, it
	 * replaces one of those weapons, which falls to the floor with its rounds and is returned. Returns null when nothing was
	 * replaced.
	 */
	const UEvacWeaponDefinition* TakeWeapon(const UEvacWeaponDefinition* Weapon);

	/**
	 * Server only. A player picks a weapon up. A firearm goes into empty hands, a replacement for the weapon in hand stays in
	 * hand, and anything else is holstered. False if it was not taken. OutSpareLeft is how many spare rounds did not fit under
	 * the limit for their type.
	 */
	bool TakeFromFloor(const UEvacWeaponDefinition* InWeapon, const FEvacWeaponRounds& InRounds, int32& OutSpareLeft);

	/** Server only. Adds a box of rounds for every firearm carried. */
	void TakeAmmoBox();

	/** Server only. Takes rounds up to the limit and returns those that did not fit. */
	int32 TakeSpareRounds(const UEvacWeaponDefinition* Weapon, const int32 LootRounds);

	/**
	 * Server only. A dead enemy drops everything. Each weapon falls from its mesh's position to the floor as a pickup, a firearm
	 * with FirearmRounds in it, and the inventory is emptied.
	 */
	void DropWeaponsAsLoot(const int32 FirearmRounds);

	/** Local player only. Also drops the rounds that go with the weapon. */
	void RequestDropActive()
	{
		RequestDropPlace(Inventory.Active);
	}

	/** Local player only. */
	void RequestDropPlace(const int32 Place);

	/** Server only. False when there is nothing to drop or dropping is not allowed now. */
	bool DropPlace(const int32 Place);

	/** Local player only. The weapon in hand stays in hand. */
	void RequestSwapPlaces(const int32 First, const int32 Second);

	/** Whether the character is alive, on their feet and not in a vehicle. */
	bool CanArrange() const;

	/**
	 * Returns how many rounds a reload would add to the magazine in hand. 0 when it is full, there are no spare rounds, or there
	 * is no firearm in hand.
	 */
	int32 GetRoundsToReload() const;

	/** Server and owner. Finishes a reload. */
	void ReloadHand();

	/** Server and owner. Takes a round out of the magazine in hand for a shot. False when it is empty. */
	bool SpendRound(const FPredictionKey& ShotKey);

	/** Server only. The owner has already spent a round on this shot, but the server refuses it. */
	void RefuseShot(const FPredictionKey& ShotKey);

	/** Owner's machine only. */
	bool HasShotsInFlight() const
	{
		return !ShotsInFlight.IsEmpty();
	}

	/**
	 * Server only. The owner applied a shot or a reload that the server refused, so the server sends the owner all its numbers.
	 */
	void CorrectOwner();

	/**
	 * Owner's machine only. No answer is coming anymore, so the server's state applies from now on. A request or a shot sent just
	 * as the survivor gets behind the wheel is lost: the survivor has no owner there, and the server takes no calls from it.
	 */
	void StopWaiting();

	/** Returns the weapon mesh in hand on this machine, null with empty hands. */
	UMeshComponent* GetActiveVisual() const;

	/** Calls Do for every weapon mesh on this machine, in hand and holstered. */
	void ForEachVisual(TFunctionRef<void(UMeshComponent*)> Do) const;

	/** Whether any mesh has been created or reattached since the last call. */
	bool ConsumeVisualsChanged()
	{
		const bool bWas = bVisualsChanged;
		bVisualsChanged = false;
		return bWas;
	}

	/** Call it, for example, after the visible mesh has changed. */
	UFUNCTION(BlueprintCallable, Category = "Evac|Equipment")
	void RefreshVisuals();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Broadcast on every machine, also when the hands become empty. */
	FOnActiveWeaponChangedDelegate OnActiveWeaponChanged;

	/** Broadcast on every machine when a weapon is added, removed or moved, or another place is in hand. */
	FSimpleMulticastDelegate OnInventoryChanged;

	/**
	 * Broadcast on the server and the owner when the rounds in GetInventory may have changed. The owner gets it at once for a
	 * shot.
	 */
	FSimpleMulticastDelegate OnRoundsChanged;

private:
	UFUNCTION()
	void OnRep_Carried()
	{
		FollowServer(/*bAnyway=*/false);
	}

	UFUNCTION()
	void OnRep_OwnerRounds()
	{
		FollowServer(/*bAnyway=*/false);
	}

	/** The owner has already done it. The server validates it, does the same and answers with the request's number either way. */
	UFUNCTION(Server, Reliable)
	void ServerSelectPlace(uint8 RequestNumber, int8 Place);

	/** The owner has already done it. The server does the same if allowed and answers with the request's number either way. */
	UFUNCTION(Server, Reliable)
	void ServerSwapPlaces(uint8 RequestNumber, uint8 A, uint8 B);

	/** Not predicted. The weapon is sent along: if the server has a different one in that place by now, nothing is dropped. */
	UFUNCTION(Server, Reliable)
	void ServerDropPlace(uint8 Place, const UEvacWeaponDefinition* Weapon);

	/** The owner. Never null. */
	AEvacCharacter* GetCharacter() const;

	/** Whether the character is alive, on foot and not carrying the gas can. */
	bool AreHandsFree() const;

	/** INDEX_NONE empties the hands. The holstered weapon keeps its rounds. */
	void SetActivePlace(const int32 Place);

	/** False when it is not allowed or both places are empty. */
	bool SwapPlaces(const int32 First, const int32 Second);

	/**
	 * Server only. Adds a weapon to the inventory by the rules. False if refused. With bInDrawFirearm a firearm goes into empty
	 * hands. OutDisplaced is the weapon that it replaced, which fell to the floor, null for none. OutSpareLeft is how many spare
	 * rounds did not fit.
	 */
	bool Take(const UEvacWeaponDefinition* InWeapon, const FEvacWeaponRounds& InRounds, const bool bInDrawFirearm,
		const UEvacWeaponDefinition*& OutDisplaced, int32& OutSpareLeft);

	/**
	 * The only way that weapons and the place in hand change, on every machine. Notifies listeners when another weapon is in
	 * hand. New does not include shots in flight.
	 */
	void Commit(const FEvacInventory& New);

	/** Enemies and the bot reload without spending spare rounds. */
	bool HasUnlimitedSpare() const;

	/** Owner's machine only. The server has received the shot, or refused the whole burst. */
	void OnShotAnswered(const int16 ShotKey);

	/** Owner's machine only. OwnerRounds has been applied, so the shots it includes stop counting. */
	void ForgetAnsweredShots();

	/** Does nothing on machines other than the server. */
	void WriteOwnerRounds();

	void TellRoundsChanged() const;

	/** Owner's machine only. Starts a request and returns its number. From now on the server's state waits for the answer. */
	uint8 BeginRequest();

	/** Client only. Takes the server's state unless an answer is still pending. With bAnyway it does not wait for the answer. */
	void FollowServer(const bool bAnyway);

	/** Holster for the weapon at that place. Null if there is none. */
	const FEvacHolster* FindHolster(const int32 Place) const;

	/** Returns null, with the old mesh destroyed, for a null weapon. */
	UMeshComponent* PrepareVisual(const int32 Place, const UEvacWeaponDefinition* Weapon);

	/** World space. The middle of the body for a weapon whose mesh is not shown. */
	FTransform GetWeaponTransform(const int32 Place) const;

	/**
	 * The inventory that this machine plays with: the server's own, the owner's prediction, or a copy of Carried on the others.
	 * The owner's shots still in flight are kept separately, in ShotsInFlight.
	 */
	UPROPERTY(Transient)
	FEvacInventory Inventory;

	/** Written by the server only. */
	UPROPERTY(Transient, ReplicatedUsing = OnRep_Carried)
	FEvacCarriedWeapons Carried;

	/** Written by the server only, replicated only to the owner. */
	UPROPERTY(Transient, ReplicatedUsing = OnRep_OwnerRounds)
	FEvacCarriedRounds OwnerRounds;

	/** Owner's machine only. The rounds last taken from the server, to detect which of them changed. */
	FEvacCarriedRounds FollowedRounds;

	/** Owner's machine only, in the order they were fired. */
	TArray<FEvacShotInFlight> ShotsInFlight;

	/** Owner's machine only. */
	uint8 LastRequest = 0;
	bool bAwaitingAnswer = false;
	FTimerHandle AnswerTimerHandle;

	/** Server only. The weapon that was in hand before a fall, a ride or PutWeaponAway. Not its place, which may change in the meantime. */
	UPROPERTY(Transient)
	TObjectPtr<const UEvacWeaponDefinition> WeaponToRestore;

	/** Server only. Retries drawing the weapon, see TakeWeaponBack. */
	FTimerHandle WeaponBackTimerHandle;

	/** One per place. Created on every machine, not replicated. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMeshComponent>> Visuals;

	bool bVisualsChanged = false;
};
