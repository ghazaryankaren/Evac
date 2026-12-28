#pragma once

#include "CoreMinimal.h"

class AActor;
class UEvacSurvivorDefinition;
class UEvacWeaponDefinition;
class UMeshComponent;
class USceneComponent;
class USkeletalMeshComponent;
struct FEvacHolster;

/**
 * The hidden body that plays the animations, the visible mesh that follows it, and the survivor they show. Dresses and arms both
 * the characters in the game and the survivors behind the menus, so they look the same. Created on the stack for one call and
 * never stored, so its raw pointers cannot outlive their objects.
 */
struct FEvacSurvivorLook
{
	/** Sets the visible mesh, its outfit and how it follows the body. With a null survivor nothing is shown. */
	void Dress() const;

	/**
	 * Attaches a one-handed item to the hand of the visible mesh, with the survivor's correction, if the survivor's data asks for
	 * it, otherwise to the hand of the body.
	 *
	 * @param Offset Relative to Socket, measured on the hand of the body.
	 */
	void AttachToHand(USceneComponent* Item, const FName Socket, const FTransform& Offset) const;

	void AttachWeaponToHand(UMeshComponent* Visual, const UEvacWeaponDefinition* Weapon) const;

	void AttachWeaponToHolster(UMeshComponent* Visual, const UEvacWeaponDefinition* Weapon, const FEvacHolster& Holster) const;

	/** Creates a component that shows the weapon, registered but not attached. It is never saved with a map. */
	static UMeshComponent* CreateWeaponVisual(AActor* Owner, const UEvacWeaponDefinition* Weapon);

	/** The component has to match the weapon's mesh type, skeletal or static. */
	static void SetWeaponMesh(UMeshComponent* Visual, const UEvacWeaponDefinition* Weapon);

	USkeletalMeshComponent* Body = nullptr;
	USkeletalMeshComponent* VisibleMesh = nullptr;
	const UEvacSurvivorDefinition* Survivor = nullptr;
};
