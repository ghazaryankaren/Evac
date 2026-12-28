#include "Cheats/EvacHUDReferences.h"

#include "Equipment/EvacWeaponDefinition.h"
#include "EvacDebug.h"
#include "InputCoreTypes.h"
#include "UI/Game/EvacGearViewModel.h"
#include "UI/Game/EvacHUDStandIn.h"
#include "UI/Game/EvacInteractionViewModel.h"
#include "UI/Game/EvacObjectiveViewModel.h"
#include "UI/Game/EvacVitalsViewModel.h"

namespace EvacHUDReferences
{
	/**
	 * The numbers, texts and screen positions match the pictures, which were made for a 1920x1080 window. The defaults are what
	 * most of the pictures share.
	 */
	struct FState
	{
		/** A survivor at 0 is down. */
		int32 Health = 0;
		int32 TeammateHealth = 82;

		FText Mission = INVTEXT("Open the checkpoint's gate");

		/** Shows the time until the helicopter arrives instead of the mission. */
		bool bHoldTimer = false;
		int32 ObjectiveNumber = 7;
		FName ObjectiveIcon = TEXT("gate");

		EEvacHUDWarning WarningKind = EEvacHUDWarning::None;
		FText WarningText;

		bool bDriving = false;

		/** Shows the weapons and the grenade: the player is on foot and not down. */
		bool bArmsFree = true;

		/** Whether the rifle is in hand, not the wrench. */
		bool bRifle = false;
		bool bAiming = false;
		int32 AmmoInMagazine = 12;
		int32 AmmoReserve = 60;

		bool bGrenadeCoolsDown = false;

		bool bObjectiveMarker = false;
		FText ObjectiveMarkerName = INVTEXT("Gas can");
		FName ObjectiveMarkerIcon = TEXT("gas");
		int32 ObjectiveMarkerMeters = 31;
		FVector2D ObjectiveMarkerPosition = FVector2D(1500.f, 1008.f);

		/** A downed teammate lies in front of the player, who is holding the button to revive them. */
		bool bTeammateMarker = false;
		bool bHitArcs = false;

		bool bPrompt = false;
		FText PromptAction = INVTEXT("Revive");
		FText PromptRefuse;
		FVector2D PromptPosition = FVector2D(987.f, 822.f);
	};

	static FText GetGameText(const TCHAR* Key)
	{
		return FText::FromStringTable(TEXT("/Game/Evac/Localization/ST_UI.ST_UI"), FTextKey(Key));
	}

	static FState MakeShelter()
	{
		FState State;
		State.Health = 100;
		State.Mission = INVTEXT("Get out of the shelter");
		State.ObjectiveNumber = 1;
		State.ObjectiveIcon = TEXT("door");
		State.bObjectiveMarker = true;
		State.ObjectiveMarkerName = INVTEXT("Door");
		State.ObjectiveMarkerIcon = TEXT("door");
		State.ObjectiveMarkerMeters = 12;
		State.ObjectiveMarkerPosition = FVector2D(1460.f, 342.f);
		State.bPrompt = true;
		State.PromptAction = INVTEXT("Pick up");
		State.PromptPosition = FVector2D(778.f, 838.f);
		return State;
	}

	static FState MakeFight()
	{
		FState State;
		State.Health = 72;
		State.Mission = INVTEXT("Find a vehicle in the garage");
		State.ObjectiveNumber = 2;
		State.ObjectiveIcon = TEXT("pickup");
		State.bRifle = true;
		State.AmmoInMagazine = 24;
		State.AmmoReserve = 90;
		State.bGrenadeCoolsDown = true;
		State.bObjectiveMarker = true;
		State.ObjectiveMarkerName = INVTEXT("Pickup");
		State.ObjectiveMarkerIcon = TEXT("pickup");
		State.ObjectiveMarkerMeters = 53;
		State.ObjectiveMarkerPosition = FVector2D(1290.f, 420.f);
		State.bHitArcs = true;
		return State;
	}

	static FState MakeDrive()
	{
		FState State;
		State.Health = 100;
		State.Mission = INVTEXT("Find fuel for the pickup");
		State.ObjectiveNumber = 3;
		State.ObjectiveIcon = TEXT("gas");
		State.bDriving = true;
		State.bArmsFree = false;
		State.bObjectiveMarker = true;
		State.bPrompt = true;
		State.PromptAction = INVTEXT("Get out");
		State.PromptRefuse = INVTEXT("No fuel. Find a gas can to fill the tank.");
		State.PromptPosition = FVector2D(1017.f, 866.f);
		return State;
	}

	static FState MakeHold()
	{
		FState State;
		State.Health = 58;
		State.Mission = FText::GetEmpty();
		State.bHoldTimer = true;
		State.ObjectiveNumber = 9;
		State.ObjectiveIcon = TEXT("heli");
		State.WarningKind = EEvacHUDWarning::Wave;
		State.WarningText = INVTEXT("Enemies from the north");
		State.bRifle = true;
		State.bAiming = true;
		return State;
	}

	static FState MakeTeammate()
	{
		FState State;
		State.Health = 41;
		State.TeammateHealth = 0;
		State.WarningKind = EEvacHUDWarning::TeammateDown;
		State.WarningText = GetGameText(TEXT("HUD.TeammateDown"));
		State.bTeammateMarker = true;
		State.bPrompt = true;
		return State;
	}

	static FState MakeDown()
	{
		FState State;
		State.WarningKind = EEvacHUDWarning::Down;
		State.WarningText = GetGameText(TEXT("HUD.Down"));
		State.bArmsFree = false;
		return State;
	}

	/** Returns the state with that name, which is also in the file name of its picture. False for any other word. */
	static bool TryGetState(const FString& InName, FState& OutState)
	{
		static const TPair<const TCHAR*, FState (*)()> States[] = {
			{ TEXT("shelter"), &MakeShelter },
			{ TEXT("fight"), &MakeFight },
			{ TEXT("drive"), &MakeDrive },
			{ TEXT("hold"), &MakeHold },
			{ TEXT("teammate"), &MakeTeammate },
			{ TEXT("down"), &MakeDown },
		};
		for (const TPair<const TCHAR*, FState (*)()>& State : States)
		{
			if (InName == State.Key)
			{
				OutState = State.Value();
				return true;
			}
		}
		return false;
	}

	static void WriteVitals(UEvacVitalsViewModel* Vitals, const FText& Name, const int32 Health)
	{
		constexpr int32 FullHealth = 100;
		if (!IsValid(Vitals))
		{
			return;
		}
		Vitals->SetSurvivorName(Name);
		Vitals->SetHealthValue(Health);
		Vitals->SetHealthShare(static_cast<float>(Health) / FullHealth);
		Vitals->SetDown(Health <= 0);
		Vitals->SetPresent(true);
	}

	static void WriteGear(const FState& State, UEvacGearViewModel* Gear)
	{
		if (!IsValid(Gear))
		{
			return;
		}
		Gear->SetCrosshair(State.bRifle ? EEvacCrosshairSource::Weapon : EEvacCrosshairSource::None);
		Gear->SetAmmoVisible(State.bRifle);
		Gear->SetAmmoInMagazine(State.AmmoInMagazine);
		Gear->SetAmmoReserve(State.AmmoReserve);
		Gear->SetWeaponVisible(State.bArmsFree);
		Gear->SetWeaponName(State.bRifle ? INVTEXT("AK") : INVTEXT("Pipe wrench"));
		Gear->SetVehicleVisible(State.bDriving);
		if (State.bArmsFree)
		{
			// Both are on the game's map, so they are loaded there.
			const UEvacWeaponDefinition* Wrench = FindObject<UEvacWeaponDefinition>(nullptr,
				TEXT("/Game/Evac/Equipment/DA_Weapon_PipeWrench.DA_Weapon_PipeWrench"));
			const UEvacWeaponDefinition* Rifle = FindObject<UEvacWeaponDefinition>(nullptr,
				TEXT("/Game/Evac/Equipment/DA_Weapon_AK.DA_Weapon_AK"));
			if (!IsValid(Wrench) || !IsValid(Rifle))
			{
				UE_LOG(LogEvacDebug, Warning, TEXT("Cheats: this map has no pipe wrench or no AK, the HUD shows empty places"));
			}
			Gear->SetPlaces({ Wrench, Rifle });
		}
		Gear->SetPlaceInHand(State.bRifle ? 1 : 0);
		Gear->SetGrenadeVisible(State.bArmsFree);
		// The reference pictures have no buttons for the inventory, the dodge and the crouch.
		Gear->SetHandsFree(false);
	}

	static void WriteObjective(const FState& State, UEvacObjectiveViewModel* Objective)
	{
		constexpr int32 NumObjectives = 10;
		constexpr int32 SecondsLeft = 47;
		if (!IsValid(Objective))
		{
			return;
		}
		Objective->SetMissionText(State.Mission);
		Objective->SetHoldTimerVisible(State.bHoldTimer);
		Objective->SetHoldSeconds(SecondsLeft);
		Objective->SetObjectiveNumber(State.ObjectiveNumber);
		Objective->SetObjectiveTotal(NumObjectives);
		Objective->SetObjectiveIcon(State.ObjectiveIcon);
		Objective->SetWarningKind(State.WarningKind);
		Objective->SetWarningText(State.WarningText);
	}

	static void WritePrompt(const FState& State, UEvacInteractionViewModel* Prompt)
	{
		if (!IsValid(Prompt))
		{
			return;
		}
		Prompt->SetPointVisible(false);
		Prompt->SetKey(EKeys::E);
		Prompt->SetKeyText(INVTEXT("E"));
		Prompt->SetActionText(State.PromptAction);
		Prompt->SetHold(State.bTeammateMarker);
		Prompt->SetRefuseText(State.PromptRefuse);
		Prompt->SetProgressVisible(State.bTeammateMarker);
		Prompt->SetHoldProgress(0.35f);
		Prompt->SetScreenPosition(State.PromptPosition);
		Prompt->SetPromptVisible(State.bPrompt);
	}

	static void WriteMarkers(const FState& State, FEvacHUDStill& OutStill)
	{
		FEvacMarkerOnScreen& Objective = OutStill.Markers[static_cast<int32>(EEvacMarker::Objective)];
		Objective.bVisible = State.bObjectiveMarker;
		Objective.Position = State.ObjectiveMarkerPosition;
		Objective.Name = State.ObjectiveMarkerName;
		Objective.Meters = State.ObjectiveMarkerMeters;
		Objective.bBehind = State.bDriving;
		Objective.Icon = State.ObjectiveMarkerIcon;

		FEvacMarkerOnScreen& Teammate = OutStill.Markers[static_cast<int32>(EEvacMarker::Teammate)];
		Teammate.bVisible = State.bTeammateMarker;
		Teammate.Position = FVector2D(820.f, 632.f);
		Teammate.Name = INVTEXT("Aaron");
		Teammate.Meters = 2;

		FEvacMarkerOnScreen& Barrel = OutStill.Markers[static_cast<int32>(EEvacMarker::Barrel)];
		Barrel.bVisible = State.bDriving;
		Barrel.Position = FVector2D(720.f, 470.f);
		Barrel.Name = GetGameText(TEXT("HUD.ShootBarrel"));
		Barrel.Meters = 38;
	}

	static FEvacHUDStill MakeStill(const FState& State)
	{
		constexpr float HipCrosshairSize = 30.f;
		constexpr float AimCrosshairSize = 16.f;
		FEvacHUDStill Still;
		Still.Heading = 45.f;
		if (State.bHitArcs)
		{
			// One hit from the left and one from behind.
			Still.HitArcs.SetNum(2);
			Still.HitArcs[0].Angle = -70.f;
			Still.HitArcs[0].Strength = 1.f;
			Still.HitArcs[1].Angle = 150.f;
			Still.HitArcs[1].Strength = 0.6f;
		}
		WriteMarkers(State, Still);
		Still.GrenadeShare = State.bGrenadeCoolsDown ? 0.5f : 1.f;
		Still.SpeedKmh = 38.f;
		Still.FuelShare = 1.f;
		Still.CrosshairSize = State.bAiming ? AimCrosshairSize : HipCrosshairSize;
		return Still;
	}
}

bool FEvacHUDReferences::TryWrite(const FString& Name, UEvacHUDStandIn* StandIn)
{
	using namespace EvacHUDReferences;
	FState State;
	if (!IsValid(StandIn) || !TryGetState(Name, State))
	{
		return false;
	}
	WriteVitals(StandIn->GetOwnVitals(), INVTEXT("Sarah"), State.Health);
	WriteVitals(StandIn->GetTeammateVitals(), INVTEXT("Aaron"), State.TeammateHealth);
	WriteGear(State, StandIn->GetGear());
	WriteObjective(State, StandIn->GetObjective());
	WritePrompt(State, StandIn->GetPrompt());
	StandIn->SetStill(MakeStill(State));
	return true;
}
