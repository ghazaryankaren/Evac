#include "Combat/EvacBodyParts.h"

#include "Characters/EvacCharacter.h"
#include "Components/SkeletalMeshComponent.h"

namespace EvacBodyParts
{
	// Bones that represent the parts in a reported hit.
	const FName Head(TEXT("head"));
	const FName Torso(TEXT("spine_03"));
	const FName Arm(TEXT("lowerarm_r"));
	const FName Leg(TEXT("calf_r"));

	/** The bone below the head. The head piece extends from the head joint along the line between the two. */
	const FName Neck(TEXT("neck_01"));

	/** A limb defined by the names of its two joints. */
	struct FBones
	{
		FName From;
		FName To;

		/** Includes the clothing. */
		float Radius = 0.f;
		EEvacBodyPart Part = EEvacBodyPart::Torso;
	};

	/** The limbs of the shared body skeleton. */
	const FBones Limbs[] = {
		{ TEXT("pelvis"), TEXT("spine_03"), 17.f, EEvacBodyPart::Torso },
		{ TEXT("spine_03"), TEXT("neck_01"), 19.f, EEvacBodyPart::Torso },
		{ TEXT("upperarm_l"), TEXT("lowerarm_l"), 7.f, EEvacBodyPart::Arm },
		{ TEXT("lowerarm_l"), TEXT("hand_l"), 6.f, EEvacBodyPart::Arm },
		{ TEXT("upperarm_r"), TEXT("lowerarm_r"), 7.f, EEvacBodyPart::Arm },
		{ TEXT("lowerarm_r"), TEXT("hand_r"), 6.f, EEvacBodyPart::Arm },
		{ TEXT("thigh_l"), TEXT("calf_l"), 10.f, EEvacBodyPart::Leg },
		{ TEXT("calf_l"), TEXT("foot_l"), 8.f, EEvacBodyPart::Leg },
		{ TEXT("thigh_r"), TEXT("calf_r"), 10.f, EEvacBodyPart::Leg },
		{ TEXT("calf_r"), TEXT("foot_r"), 8.f, EEvacBodyPart::Leg },
	};
	constexpr float HeadRadius = 13.f;

	/** From the head joint to the center of the skull. */
	constexpr float HeadUp = 10.f;

	/** Room for every limb and the head. */
	constexpr int32 MaxPieces = 12;
}

EEvacBodyPart FEvacBodyParts::Choose(const TConstArrayView<FPiece> Pieces, const FVector& Start, const FVector& Way)
{
	const FVector Direction = Way.GetSafeNormal();
	if (Direction.IsNearlyZero())
	{
		return EEvacBodyPart::Torso;
	}
	// Longer than any shot, cm.
	constexpr double Far = 100000.0;
	const FVector End = Start + Direction * Far;

	EEvacBodyPart Through = EEvacBodyPart::Torso;
	double ThroughAt = TNumericLimits<double>::Max();
	EEvacBodyPart Nearest = EEvacBodyPart::Torso;
	double NearestGap = TNumericLimits<double>::Max();
	for (const FPiece& Piece : Pieces)
	{
		FVector OnLine;
		FVector OnPiece;
		FMath::SegmentDistToSegmentSafe(Start, End, Piece.From, Piece.To, OnLine, OnPiece);
		const double Aside = FVector::Dist(OnLine, OnPiece);
		const double Gap = Aside - Piece.Radius;
		if (Gap <= 0.0)
		{
			// Where the line enters the piece: with a thick one that is before its center line.
			const double HalfChord = FMath::Sqrt(FMath::Square(Piece.Radius) - FMath::Square(Aside));
			const double EntersAt = FVector::DotProduct(OnLine - Start, Direction) - HalfChord;
			if (EntersAt < ThroughAt)
			{
				ThroughAt = EntersAt;
				Through = Piece.Part;
			}
		}
		else if (Gap < NearestGap && Piece.Part != EEvacBodyPart::Head)
		{
			NearestGap = Gap;
			Nearest = Piece.Part;
		}
	}
	return ThroughAt < TNumericLimits<double>::Max() ? Through : Nearest;
}

EEvacBodyPart FEvacBodyParts::Find(const AEvacCharacter* Body, const FVector& Start, const FVector& Way)
{
	if (!IsValid(Body))
	{
		return EEvacBodyPart::Torso;
	}
	const USkeletalMeshComponent* Mesh = Body->GetMesh();
	if (!IsValid(Mesh) || !Mesh->DoesSocketExist(EvacBodyParts::Head))
	{
		return EEvacBodyPart::Torso;
	}
	TArray<FPiece, TInlineAllocator<EvacBodyParts::MaxPieces>> Pieces;
	for (const EvacBodyParts::FBones& Limb : EvacBodyParts::Limbs)
	{
		Pieces.Add({ Mesh->GetSocketLocation(Limb.From), Mesh->GetSocketLocation(Limb.To), Limb.Radius, Limb.Part });
	}
	const FVector Neck = Mesh->GetSocketLocation(EvacBodyParts::Neck);
	const FVector Head = Mesh->GetSocketLocation(EvacBodyParts::Head);
	const FVector Crown = Head + (Head - Neck).GetSafeNormal() * EvacBodyParts::HeadUp;
	Pieces.Add({ Head, Crown, EvacBodyParts::HeadRadius, EEvacBodyPart::Head });
	return Choose(Pieces, Start, Way);
}

FName FEvacBodyParts::GetBone(const EEvacBodyPart Part)
{
	switch (Part)
	{
	case EEvacBodyPart::Head:
		return EvacBodyParts::Head;
	case EEvacBodyPart::Arm:
		return EvacBodyParts::Arm;
	case EEvacBodyPart::Leg:
		return EvacBodyParts::Leg;
	default:
		return EvacBodyParts::Torso;
	}
}

EEvacBodyPart FEvacBodyParts::GetPart(const FName Bone)
{
	if (Bone == EvacBodyParts::Head)
	{
		return EEvacBodyPart::Head;
	}
	if (Bone == EvacBodyParts::Arm)
	{
		return EEvacBodyPart::Arm;
	}
	if (Bone == EvacBodyParts::Leg)
	{
		return EEvacBodyPart::Leg;
	}
	return EEvacBodyPart::Torso;
}

EEvacBodyPart FEvacBodyParts::Check(const AEvacCharacter* Target, const EEvacBodyPart Reported, const FVector& Place)
{
	if (!IsValid(Target) || Reported != EEvacBodyPart::Head)
	{
		return Reported;
	}
	// On the server the target may have moved already, but not up or down: a hit this far below its head is not a headshot, cm.
	constexpr double Slack = 40.0;
	const USkeletalMeshComponent* Mesh = Target->GetMesh();
	const bool bHasHead = IsValid(Mesh) && Mesh->DoesSocketExist(EvacBodyParts::Head);
	const double HeadHeight = bHasHead ? Mesh->GetSocketLocation(EvacBodyParts::Head).Z : Target->GetPawnViewLocation().Z;
	return Place.Z > HeadHeight - Slack ? EEvacBodyPart::Head : EEvacBodyPart::Torso;
}
