#include "EvacGameplayTags.h"

namespace UE::Evac::GameplayTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Interact, "Ability.Interact", "The interaction ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Interact, "Event.Interact", "Starts an interaction; the payload carries the interactable.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Interacting, "State.Interacting", "Holding an interaction; movement input cancels it.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_InteractFinish, "Ability.InteractFinish", "Plays the end of a completed hold.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_InteractFinish, "Event.InteractFinish",
		"Sent by the server to finish a hold; the payload carries the interactable.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_FinishingInteraction, "State.FinishingInteraction",
		"Playing the end of an interaction; movement input is ignored.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller_Damage, "SetByCaller.Damage",
		"Damage of one hit, set by the attacker on the damage effect.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller_OwnSideShare, "SetByCaller.OwnSideShare",
		"The share of a hit its maker's own side takes (a blast's).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Melee, "Damage.Melee", "The damage of a melee hit. It interrupts the target's own swing.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SetByCaller_Regen, "SetByCaller.Regen", "Health that comes back every second.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_RecentlyHurt, "State.RecentlyHurt", "Hit a moment ago; health does not come back yet.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dead, "State.Dead", "No health left; abilities and input stop.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_GettingUp, "State.GettingUp", "Getting up from the ground; abilities wait.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Melee, "Ability.Melee", "The melee combo ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Attacking, "State.Attacking", "Swinging a tool; movement input waits.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Fire, "Ability.Fire", "Firing the rifle.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Reload, "Ability.Reload", "Reloading the rifle.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Aim, "Ability.Aim", "Aiming down the rifle.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Reloading, "State.Reloading", "Reloading; no shots.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Aiming, "State.Aiming", "Aiming: tighter spread, closer camera, slower walk.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Weapon_Fire, "GameplayCue.Weapon.Fire", "A rifle shot: muzzle flash, tracer, impact.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Melee_Hit, "GameplayCue.Melee.Hit", "A melee blow landed: sound and sparks.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Dodge, "Ability.Dodge", "The dodge.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Dodge, "Event.Dodge", "Starts a dodge; the payload carries the direction.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dodging, "State.Dodging", "Dodging; movement input and attacks wait.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Invulnerable, "State.Invulnerable", "Hits do nothing.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Unaware, "State.Unaware", "An enemy that has not noticed anyone; the first hit is stronger.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_AI_TargetChanged, "Event.AI.TargetChanged", "Somebody to fight appeared or is gone.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_AI_AlarmChanged, "Event.AI.AlarmChanged", "Alarmed, or calm again.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_AI_LiftChanged, "Event.AI.LiftChanged", "The bot has somebody to lift, or nobody any more.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_AI_RideChanged, "Event.AI.RideChanged", "The bot has to ride with its player, or not any more.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Grenade, "Ability.Grenade", "The grenade throw.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Throwing, "State.Throwing", "Throwing a grenade.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Objective_PlayersArmed, "Objective.PlayersArmed", "Every player carries a weapon taken from the floor.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Objective_GasCanTaken, "Objective.GasCanTaken", "A survivor took the gas can.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Objective_TankFilled, "Objective.TankFilled", "The vehicle's tank was filled.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Objective_ExitCleared, "Objective.ExitCleared",
		"What stood in the vehicle's way out was pushed aside (a pushable's event).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Objective_KeysTaken, "Objective.KeysTaken", "A survivor took the vehicle's keys.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Objective_VehicleLocked, "Objective.VehicleLocked",
		"A player came to a door of the locked vehicle and was told it is locked.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Objective_TankFoundEmpty, "Objective.TankFoundEmpty",
		"A survivor sat at the wheel of the vehicle with its tank empty.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Objective_Driving, "Objective.Driving", "A survivor sat at the wheel of a fueled vehicle.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Objective_HelicopterCalled, "Objective.HelicopterCalled", "The radio called the helicopter.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Objective_ShelterOpened, "Objective.ShelterOpened", "The shelter's door was opened (a door's event).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Objective_VehicleFound, "Objective.VehicleFound",
		"A survivor reached the vehicle (a checkpoint's event).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Objective_FenceRammed, "Objective.FenceRammed", "The fence was rammed (a ram fence's event).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Objective_GateOpened, "Objective.GateOpened", "The checkpoint's gate was opened (a door's event).");
}
