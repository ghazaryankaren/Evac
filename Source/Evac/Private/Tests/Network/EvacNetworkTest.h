#pragma once

#if WITH_EDITOR

#include "Tests/Network/EvacMapNetworkComponent.h"

#if ENABLE_PIE_NETWORK_TEST

#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacDamageLibrary.h"
#include "CQTest.h"
#include "Engine/HitResult.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/PackageMapClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "GameFramework/PlayerController.h"

/**
 * What every Evac network test has: one play session on one of the game's maps with a host and a guest, the guest under lag, and
 * both survivors on the server. Both machines live in one process, so nothing stops a test from passing an actor of one world to
 * a call in the other. FindCopy returns the other machine's copy.
 *
 * To declare a test class: TEST_CLASS_WITH_BASE_AND_FLAGS(<Name>, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext).
 */
template <typename InDerivedType, typename InAsserterType>
struct TEvacNetworkTest : public TTest<InDerivedType, InAsserterType>
{
	using FState = FEvacMapNetworkComponent::FState;

	/** Each way, so a request and its answer take 150 ms. */
	static constexpr int32 LagMilliseconds = 75;

	/** More than anyone's health. */
	static constexpr float DeadlyDamage = 10000.f;

	static constexpr float HealthTolerance = 0.01f;

	/**
	 * Game time, s, longer than a request and its answer take. Whatever still holds after it does not depend on the last packet.
	 */
	static constexpr double SettleSeconds = 0.5;

	/** An asset, because a weapon created with NewObject, as in the unit tests, would reach the guest as null. */
	static constexpr const TCHAR* RiflePath = TEXT("/Game/Evac/Equipment/DA_Weapon_AK.DA_Weapon_AK");

	static constexpr const TCHAR* EnemyClassPath = TEXT("/Game/Evac/Blueprints/BP_EvacEnemy.BP_EvacEnemy_C");

	FEvacMapNetworkComponent Network{ this->TestRunner, this->TestCommandBuilder, this->bInitializing };

	TWeakObjectPtr<UWorld> ServerWorld;
	TWeakObjectPtr<AEvacSurvivorCharacter> ServerHost;
	TWeakObjectPtr<AEvacSurvivorCharacter> ServerGuest;

	/** A test with its own BEFORE_EACH calls this one first. */
	BEFORE_EACH()
	{
		Network.BuildWithGuest(GetMapPackage(), MakeLag());
	}

	/** A flat floor with a navmesh, three player starts, a pickup with an empty tank and a few weapons. */
	virtual const TCHAR* GetMapPackage() const
	{
		return TEXT("/Game/Evac/Maps/L_GymDrive");
	}

	static FPacketSimulationSettings MakeLag()
	{
		FPacketSimulationSettings Lag;
		Lag.PktLag = LagMilliseconds;
		return Lag;
	}

	/** Sets the packet loss for what this machine sends. */
	static void SetLoss(const FState& State, const int32 LossPercent)
	{
		FPacketSimulationSettings Settings = MakeLag();
		Settings.PktLoss = LossPercent;
		State.World->GetNetDriver()->SetPacketSimulationSettings(Settings);
	}

	/** The first step of a test. Passes at once, because the setup ends only when the guest has a survivor. */
	void FindSurvivors()
	{
		Network.UntilServer(TEXT("Both survivors on the server"), [this](FState& State)
		{
			return FindSurvivorsOnServer(State);
		});
	}

	/** Returns this machine's own survivor: the host's on the server, the guest's on the guest's machine. */
	static AEvacSurvivorCharacter* FindOwnSurvivor(const FState& State)
	{
		const APlayerController* Controller = IsValid(State.World) ? State.World->GetFirstPlayerController() : nullptr;
		return IsValid(Controller) ? Cast<AEvacSurvivorCharacter>(Controller->GetPawn()) : nullptr;
	}

	/**
	 * Server only. Puts a survivor on the floor at a spot, the way the game returns one to a checkpoint. Returns the center of
	 * the survivor.
	 */
	static FVector PlaceAt(AEvacSurvivorCharacter* Survivor, const FVector2D& Spot)
	{
		if (!IsValid(Survivor))
		{
			return FVector::ZeroVector;
		}
		const FVector Location(Spot, Survivor->GetActorLocation().Z);
		Survivor->TeleportTo(Location, FRotator::ZeroRotator, /*bIsATest=*/ false, /*bNoCheck=*/ true);
		return Location;
	}

	/** Whether a machine's copy of a survivor has arrived where the server put it. False for null. */
	static bool IsAt(const AEvacSurvivorCharacter* Survivor, const FVector& Location)
	{
		constexpr double Tolerance = 30.0;
		return IsValid(Survivor) && FVector::Dist2D(Survivor->GetActorLocation(), Location) < Tolerance;
	}

	/** Server: at the start of the map the vehicle drops onto its suspension and pushes away whoever stands at it. */
	bool StandsOnWheels(const FState& State, const AActor* Vehicle)
	{
		constexpr double Still = 5.0;
		return HasSettled(State, IsValid(Vehicle) && Vehicle->GetVelocity().Size() < Still);
	}

	/** Server: moves the gym's vehicle away from the block that stands by its driver's side. */
	static void MoveToOpenFloor(AActor* Vehicle)
	{
		if (IsValid(Vehicle))
		{
			const FVector OpenFloor(-1500.0, -3000.0, Vehicle->GetActorLocation().Z);
			Vehicle->SetActorLocation(OpenFloor, /*bSweep=*/ false, /*OutSweepHitResult=*/ nullptr, ETeleportType::TeleportPhysics);
		}
	}

	/** On the guest's machine, turns the camera to the survivor's side. The body must follow, see FacesAside. */
	void LookAside(const FState& State)
	{
		constexpr float Aside = 90.f;
		APlayerController* Player = State.World->GetFirstPlayerController();
		const AEvacSurvivorCharacter* Own = FindOwnSurvivor(State);
		if (IsValid(Player) && IsValid(Own))
		{
			AsideYaw = Own->GetActorRotation().Yaw + Aside;
			Player->SetControlRotation(FRotator(0.f, AsideYaw.GetValue(), 0.f));
		}
	}

	/** Whether this copy of the survivor has turned to where LookAside turned the camera. */
	bool FacesAside(const AEvacSurvivorCharacter* Survivor) const
	{
		constexpr float Tolerance = 5.f;
		return IsValid(Survivor)
			&& AsideYaw.IsSet()
			&& FMath::Abs(FMath::FindDeltaAngleDegrees(Survivor->GetActorRotation().Yaw, AsideYaw.GetValue())) < Tolerance;
	}

	/**
	 * Server only. A deadly hit through the game's only damage function. Without a source it has no attacker, so no side weakens
	 * it.
	 */
	static bool HitDeadly(AEvacCharacter* Target, AEvacCharacter* Source = nullptr)
	{
		return UEvacDamageLibrary::ApplyDamage(Source, Target, DeadlyDamage, FHitResult());
	}

	/** As the player sees it on this machine, including shots still on their way to the server. INDEX_NONE for null. */
	static int32 GetMagazineInHand(const AEvacSurvivorCharacter* Survivor)
	{
		if (!IsValid(Survivor))
		{
			return INDEX_NONE;
		}
		const UEvacEquipmentComponent* Equipment = Survivor->GetEquipment();
		return Equipment->GetMagazineAt(Equipment->GetActivePlace());
	}

	/**
	 * Polled every frame. Returns true once bHolds has been true for SettleSeconds without a break. Supports one wait at a time.
	 */
	bool HasSettled(const FState& State, const bool bHolds)
	{
		const double Now = State.World->GetTimeSeconds();
		if (!bHolds)
		{
			HoldsSince.Reset();
			return false;
		}
		if (!HoldsSince.IsSet())
		{
			HoldsSince = Now;
		}
		if (Now - HoldsSince.GetValue() < SettleSeconds)
		{
			return false;
		}
		// The next wait starts from scratch.
		HoldsSince.Reset();
		return true;
	}

	/** Returns the only actor of a class on the map, null if there is none. */
	template <typename InActorType>
	static InActorType* FindOnly(const FState& State)
	{
		const TActorIterator<InActorType> Actor(State.World);
		return Actor ? *Actor : nullptr;
	}

	/** Returns another machine's copy of a server actor, found by its network ID. Null until it has arrived. */
	template <typename InActorType>
	InActorType* FindCopy(const UWorld* OtherWorld, const TWeakObjectPtr<InActorType>& ServerActor) const
	{
		const UNetDriver* ServerDriver = ServerWorld.IsValid() ? ServerWorld->GetNetDriver() : nullptr;
		const UNetDriver* OtherDriver = IsValid(OtherWorld) ? OtherWorld->GetNetDriver() : nullptr;
		if (!IsValid(ServerDriver) || !IsValid(OtherDriver) || !ServerActor.IsValid())
		{
			return nullptr;
		}
		// Evac replicates without Iris, which keeps no such cache.
		const TSharedPtr<FNetGUIDCache>& ServerCache = ServerDriver->GetNetGuidCache();
		const TSharedPtr<FNetGUIDCache>& OtherCache = OtherDriver->GetNetGuidCache();
		if (!ServerCache.IsValid() || !OtherCache.IsValid())
		{
			return nullptr;
		}
		const FNetworkGUID Id = ServerCache->GetNetGUID(ServerActor.Get());
		if (!Id.IsValid())
		{
			return nullptr;
		}
		return Cast<InActorType>(OtherCache->GetObjectFromNetGUID(Id, /*bIgnoreMustBeMapped=*/ true));
	}

private:
	bool FindSurvivorsOnServer(const FState& ServerState)
	{
		ServerWorld = ServerState.World;
		ServerHost = FindOwnSurvivor(ServerState);
		ServerGuest = FindGuestOnServer(ServerState);
		return ServerHost.IsValid() && ServerGuest.IsValid();
	}

	/** Server only. Returns the guest's survivor, null if the guest has none yet. */
	static AEvacSurvivorCharacter* FindGuestOnServer(const FState& ServerState)
	{
		if (ServerState.ClientConnections.IsEmpty() || !IsValid(ServerState.ClientConnections[0]))
		{
			return nullptr;
		}
		const APlayerController* Controller = ServerState.ClientConnections[0]->PlayerController.Get();
		return IsValid(Controller) ? Cast<AEvacSurvivorCharacter>(Controller->GetPawn()) : nullptr;
	}

	/** For HasSettled: world time since when the condition has held, s. */
	TOptional<double> HoldsSince;

	/** Where LookAside turned the camera, degrees. */
	TOptional<float> AsideYaw;
};

#endif // ENABLE_PIE_NETWORK_TEST

#endif // WITH_EDITOR
