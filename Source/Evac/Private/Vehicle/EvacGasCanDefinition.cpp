#include "Vehicle/EvacGasCanDefinition.h"

#include "Engine/SkeletalMesh.h"
#include "Interaction/EvacInteractionDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "EvacGasCanDefinition"

namespace EvacGasCanDefinition
{
	/** 0 until Start, 1 from Start + Duration, with an eased ramp in between. */
	float GetRamp(const float Time, const float Start, const float Duration)
	{
		return FMath::SmoothStep(0.f, 1.f, (Time - Start) / FMath::Max(Duration, UE_KINDA_SMALL_NUMBER));
	}
}

void UEvacGasCanDefinition::GetPourWeights(const float InElapsed, const float InHold, float& OutCanUp, float& OutLeftHand,
	float& OutLeftAtCap) const
{
	using namespace EvacGasCanDefinition;
	const float Down = 1.f - GetRamp(InElapsed, InHold - PourLowerTime, PourLowerTime);
	OutCanUp = GetRamp(InElapsed, PourLiftStartTime, PourLiftTime) * Down;
	OutLeftHand = GetRamp(InElapsed, 0.f, PourReachCapTime) * Down;
	OutLeftAtCap = 1.f - GetRamp(InElapsed, PourLiftStartTime, PourLiftTime);
}

float UEvacGasCanDefinition::GetPouredShare(const float Elapsed, const float Hold) const
{
	const float Start = PourLiftStartTime + PourLiftTime;
	return FMath::Clamp((Elapsed - Start) / FMath::Max(Hold - PourLowerTime - Start, UE_KINDA_SMALL_NUMBER), 0.f, 1.f);
}

FTransform UEvacGasCanDefinition::GetPourBone(const FVector& Cap, const float FacingYaw) const
{
	const FQuat Facing(FRotator(0.f, FacingYaw, 0.f));
	const FQuat Rotation = Facing * PourBoneRotation.Quaternion();
	const FVector SpoutAt = Cap + Facing.RotateVector(PourSpoutOffset);
	return FTransform(Rotation, SpoutAt - Rotation.RotateVector(PourSpout));
}

FTransform UEvacGasCanDefinition::GetPourHand(const FVector& Cap, const float FacingYaw) const
{
	// The bone is relative to the can's root (Bone = CarriedBone * Root), and the root to the hand (Root = HandOffset * Hand).
	const FTransform Root = CarriedBone.Inverse() * GetPourBone(Cap, FacingYaw);
	return HandOffset.Inverse() * Root;
}

FVector UEvacGasCanDefinition::GetPourLeftHandOnCan(const FVector& Cap, const float FacingYaw) const
{
	return GetPourBone(Cap, FacingYaw).TransformPosition(PourLeftGrip);
}

FVector UEvacGasCanDefinition::GetPourLeftHandAtCap(const FVector& Cap, const float FacingYaw) const
{
	return Cap + FQuat(FRotator(0.f, FacingYaw, 0.f)).RotateVector(PourCapHand);
}

#if WITH_EDITOR
EDataValidationResult UEvacGasCanDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (!IsValid(Mesh))
	{
		Context.AddError(LOCTEXT("NoMesh", "Gas can has no mesh."));
		Result = EDataValidationResult::Invalid;
	}
	if (!IsValid(PickupInteraction))
	{
		Context.AddError(LOCTEXT("NoPickup", "Gas can has no pickup interaction, it could not be taken from the ground."));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
