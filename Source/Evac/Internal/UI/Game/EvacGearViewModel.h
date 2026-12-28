#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "UI/Common/EvacViewModelText.h"
#include "EvacGearViewModel.generated.h"

class AEvacSurvivorCharacter;
class AEvacVehicle;
class APawn;
class APlayerController;
class UEvacWeaponDefinition;

/** What the crosshair shows the spread of. */
UENUM(BlueprintType)
enum class EEvacCrosshairSource : uint8
{
	None,
	/** The firearm in hand. */
	Weapon,
	/** The vehicle's gun, manned by this player. */
	Turret
};

/**
 * What the local player holds and drives, for the HUD. Updates on events from the survivor, the equipment and the vehicle. The
 * setters are public only for UEvacHUDStandIn, whose models follow nobody.
 *
 * Values that change nearly every frame are not fields, because every field change is a broadcast. The widget that draws them
 * reads them from here while it is visible.
 */
UCLASS(BlueprintType)
class UEvacGearViewModel final : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	/**
	 * Starts showing this player's survivor. Calling it again with the same survivor and pawn does nothing, so any event may call
	 * it. A null survivor keeps the last values.
	 */
	void Follow(const APlayerController* Player, AEvacSurvivorCharacter* NewSurvivor);

	const AEvacSurvivorCharacter* GetSurvivor() const
	{
		return Survivor.Get();
	}

	/** 0 right after a throw, 1 when ready. */
	float GetGrenadeShare() const;

	/** Never negative. 0 without a vehicle. */
	float GetSpeedKmh() const;

	/** 0 to 1. 0 without a vehicle. */
	float GetFuelShare() const;

	void SetAmmoVisible(const bool bInVisible)
	{
		UE_MVVM_SET_PROPERTY_VALUE(bAmmoVisible, bInVisible);
	}
	bool IsAmmoVisible() const
	{
		return bAmmoVisible;
	}

	void SetAmmoInMagazine(const int32 InValue)
	{
		UE_MVVM_SET_PROPERTY_VALUE(AmmoInMagazine, InValue);
	}
	int32 GetAmmoInMagazine() const
	{
		return AmmoInMagazine;
	}

	void SetAmmoReserve(const int32 InValue)
	{
		UE_MVVM_SET_PROPERTY_VALUE(AmmoReserve, InValue);
	}
	int32 GetAmmoReserve() const
	{
		return AmmoReserve;
	}

	void SetWeaponName(const FText& InText)
	{
		UE::Evac::ViewModel::SetText(this, WeaponName, InText, ThisClass::FFieldNotificationClassDescriptor::WeaponName);
	}
	const FText& GetWeaponName() const
	{
		return WeaponName;
	}

	void SetWeaponVisible(const bool bInVisible)
	{
		UE_MVVM_SET_PROPERTY_VALUE(bWeaponVisible, bInVisible);
	}
	bool IsWeaponVisible() const
	{
		return bWeaponVisible;
	}

	void SetCrosshair(const EEvacCrosshairSource InCrosshair)
	{
		UE_MVVM_SET_PROPERTY_VALUE(Crosshair, InCrosshair);
	}
	EEvacCrosshairSource GetCrosshair() const
	{
		return Crosshair;
	}

	void SetPlaces(const TArray<TObjectPtr<const UEvacWeaponDefinition>>& InPlaces)
	{
		UE_MVVM_SET_PROPERTY_VALUE(Places, InPlaces);
	}

	/** Null for a place without a button. */
	const UEvacWeaponDefinition* GetWeaponAt(const int32 Place) const
	{
		return Places.IsValidIndex(Place) ? Places[Place].Get() : nullptr;
	}

	/** Whether any place has a button. */
	bool HasAnyWeapon() const;

	void SetPlaceInHand(const int32 InPlace)
	{
		UE_MVVM_SET_PROPERTY_VALUE(PlaceInHand, InPlace);
	}
	int32 GetPlaceInHand() const
	{
		return PlaceInHand;
	}

	void SetHandsFree(const bool bInFree)
	{
		UE_MVVM_SET_PROPERTY_VALUE(bHandsFree, bInFree);
	}
	bool AreHandsFree() const
	{
		return bHandsFree;
	}

	void SetGrenadeVisible(const bool bInVisible)
	{
		UE_MVVM_SET_PROPERTY_VALUE(bGrenadeVisible, bInVisible);
	}
	bool IsGrenadeVisible() const
	{
		return bGrenadeVisible;
	}

	void SetVehicleVisible(const bool bInVisible)
	{
		UE_MVVM_SET_PROPERTY_VALUE(bVehicleVisible, bInVisible);
	}
	bool IsVehicleVisible() const
	{
		return bVehicleVisible;
	}

private:
	void Unfollow();

	/** Looks up the vehicle again and subscribes to its gun. */
	void FollowVehicle();
	void UnfollowVehicle();

	/** Reads everything from the survivor. */
	void Refresh();
	void RefreshRounds();
	void RefreshGrenade();
	EEvacCrosshairSource ChooseCrosshair() const;

	void OnGearChanged();
	void OnRoundsChanged();
	void OnVehicleChanged();

	TWeakObjectPtr<AEvacSurvivorCharacter> Survivor;

	/** While the player drives, this is the vehicle and not the survivor. */
	TWeakObjectPtr<const APawn> Pawn;

	TWeakObjectPtr<const AEvacVehicle> Vehicle;

	/** The survivor is on foot with a firearm in hand. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Gear", meta = (AllowPrivateAccess = "true"))
	bool bAmmoVisible = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Gear", meta = (AllowPrivateAccess = "true"))
	int32 AmmoInMagazine = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Gear", meta = (AllowPrivateAccess = "true"))
	int32 AmmoReserve = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Gear", meta = (AllowPrivateAccess = "true"))
	FText WeaponName;

	/** The survivor is on foot, not down, and holds something. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Gear", meta = (AllowPrivateAccess = "true"))
	bool bWeaponVisible = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Gear", meta = (AllowPrivateAccess = "true"))
	EEvacCrosshairSource Crosshair = EEvacCrosshairSource::None;

	/** Weapons that can be taken in hand now, by place in FEvacInventory. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Gear", meta = (AllowPrivateAccess = "true"))
	TArray<TObjectPtr<const UEvacWeaponDefinition>> Places;

	/** INDEX_NONE with empty hands. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Gear", meta = (AllowPrivateAccess = "true"))
	int32 PlaceInHand = INDEX_NONE;

	/** See AEvacCharacter::HasFreeHands. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Gear", meta = (AllowPrivateAccess = "true"))
	bool bHandsFree = false;

	/** A throw is possible, or will be after the cooldown. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Gear", meta = (AllowPrivateAccess = "true"))
	bool bGrenadeVisible = true;

	/** World time, s. */
	UPROPERTY(BlueprintReadOnly, Category = "HUD|Gear", meta = (AllowPrivateAccess = "true"))
	double GrenadeReadyTime = 0.0;

	/** In s. 0 without a grenade. */
	UPROPERTY(BlueprintReadOnly, Category = "HUD|Gear", meta = (AllowPrivateAccess = "true"))
	float GrenadeCooldown = 0.f;

	/** The player sits in the pickup, not in the helicopter. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Gear", meta = (AllowPrivateAccess = "true"))
	bool bVehicleVisible = false;
};
