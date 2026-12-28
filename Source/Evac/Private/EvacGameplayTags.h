#pragma once

#include "NativeGameplayTags.h"

/**
 * The gameplay tags used by C++ code. Declared natively, so that a typo is a compile error and the tags exist before any asset
 * loads. The descriptions for designers are next to the definitions in the .cpp file.
 */
namespace UE::Evac::GameplayTags
{
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Interact);

	/** Starts an interaction. The payload carries the interactable component. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Interact);

	/** The character is holding an interaction, such as opening a door. Movement input cancels it. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Interacting);

	/** The ability that plays the finish of a completed hold, such as the kick that opens a stuck door. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_InteractFinish);

	/** Sent by the server to start that ability. The payload carries the interactable component. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_InteractFinish);

	/** The character is playing the finish of an interaction. Movement input is ignored until it ends. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_FinishingInteraction);

	/** The damage of one hit. Set by the attacker on the damage effect and read by the damage calculation. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_Damage);

	/** The share of a hit that the attacker's own side takes, 0 to 1. Above 0 only for explosions. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_OwnSideShare);

	/** On the damage effect of a melee hit. Such a hit interrupts the target's own swing. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Melee);

	/** Health regenerated per second. Set by the server from the survivor's data. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(SetByCaller_Regen);

	/** The character was hit recently, so health does not regenerate yet. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_RecentlyHurt);

	/** The character has no health left. Abilities and input stop. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dead);

	/** The survivor is getting up after a revive. No ability may start, because its montage would cut the get-up short. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_GettingUp);

	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Melee);

	/** The character is swinging a tool. Movement input waits until the swing or its recovery ends. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Attacking);

	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Fire);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Reload);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Aim);

	/** The character is reloading. No shots until it ends. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Reloading);

	/**
	 * The character is aiming down sights: tighter spread, closer camera, slower walk. Only the owner and the server have this
	 * tag.
	 */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Aiming);

	/** A shot: muzzle flash, tracer and impact on every machine. The shooter's own is predicted. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Weapon_Fire);

	/** A melee hit landed: sound and sparks on every machine. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Melee_Hit);

	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Dodge);

	/** Starts a dodge. The payload carries its direction. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Dodge);

	/** The character is dodging. Movement input and attacks wait. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dodging);

	/** Hits have no effect. For the start of a dodge. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Invulnerable);

	/** The enemy has not noticed anyone yet. The first hit on it is stronger. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Unaware);

	/** For the StateTree of an AI-driven character: it has someone to fight now, or no one anymore. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_AI_TargetChanged);

	/** For the StateTree of an AI-driven character: it was alarmed, or it stood down. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_AI_AlarmChanged);

	/** For the bot's StateTree: there is someone to revive now, or no one anymore. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_AI_LiftChanged);

	/** For the bot's StateTree: it has to ride with its player now, or not anymore. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_AI_RideChanged);

	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Grenade);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Throwing);

	// Events that complete objective steps. Code reports the events of unique objects, such as the vehicle. A door, a checkpoint
	// or a fence reports the one that the level designer assigned to it.

	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Objective_GasCanTaken);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Objective_PlayersArmed);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Objective_TankFilled);

	/** The obstacle on the vehicle's way out was pushed aside. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Objective_ExitCleared);

	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Objective_KeysTaken);

	/** A player found out at a door that the vehicle is locked. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Objective_VehicleLocked);

	/** A survivor got behind the wheel of the vehicle while its tank was empty. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Objective_TankFoundEmpty);

	/** A survivor is behind the wheel of the fueled vehicle. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Objective_Driving);

	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Objective_HelicopterCalled);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Objective_ShelterOpened);

	/** A survivor reached the vehicle. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Objective_VehicleFound);

	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Objective_FenceRammed);

	/** The gate at the checkpoint was opened. */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Objective_GateOpened);
}
