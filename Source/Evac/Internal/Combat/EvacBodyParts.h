#pragma once

#include "CoreMinimal.h"
#include "EvacBodyParts.generated.h"

class AEvacCharacter;

UENUM()
enum class EEvacBodyPart : uint8
{
	/** Also the default when the part is not known. */
	Torso,
	/** The neck does not count. */
	Head,
	Arm,
	Leg
};

/** Damage multipliers of a weapon's bullets by body part. */
USTRUCT(BlueprintType)
struct FEvacBodyPartDamage
{
	GENERATED_BODY()

	float Get(const EEvacBodyPart Part) const
	{
		switch (Part)
		{
		case EEvacBodyPart::Head:
			return Head;
		case EEvacBodyPart::Torso:
			return Torso;
		default:
			return Limbs;
		}
	}

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0"))
	float Head = 2.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0"))
	float Torso = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0"))
	float Limbs = 0.75f;
};

/**
 * Finds the body part that a shot hits. The shot itself stops at the capsule, so the part is found by following its line through
 * the bones of the animated body: the part it passes through, or else the nearest one.
 *
 * This is decided on the shooter's machine, where the target stands where the shooter saw it. The part is sent to the server as
 * the bone name of the reported hit.
 */
struct FEvacBodyParts
{
	/** A limb between two joints, in world space: everything within Radius of the line between them. */
	struct FPiece
	{
		FVector From;
		FVector To;
		float Radius = 0.f;
		EEvacBodyPart Part = EEvacBodyPart::Torso;
	};

	/**
	 * Returns the part of the first piece that the line from Start along Way passes through. If it passes through none, returns
	 * the nearest one, but never the head: a near miss is not a headshot. Returns the torso if there are no pieces. Way may have
	 * any length.
	 */
	static EEvacBodyPart Choose(const TConstArrayView<FPiece> Pieces, const FVector& Start, const FVector& Way);

	/** Runs Choose on a character as posed on this machine. Returns the torso without a character. */
	static EEvacBodyPart Find(const AEvacCharacter* Body, const FVector& Start, const FVector& Way);

	/** The bone that represents a part in a reported hit: FHitResult replicates its bone name. */
	static FName GetBone(const EEvacBodyPart Part);

	/** Returns the torso for an unknown bone. */
	static EEvacBodyPart GetPart(const FName Bone);

	/** Server only. Returns the part a reported hit counts for. A headshot is accepted only at the height of the target's head. */
	static EEvacBodyPart Check(const AEvacCharacter* Target, const EEvacBodyPart Reported, const FVector& Place);
};
