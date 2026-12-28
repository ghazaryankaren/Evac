#include "Animation/EvacVisibleAnimInstance.h"

#include "Animation/EvacAnimInstance.h"
#include "Characters/EvacCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Frontend/EvacMenuSurvivor.h"

namespace EvacVisibleFeet
{
	// Bone names shared by both skeletons, left then right.
	const FName Ankles[2] = { TEXT("foot_l"), TEXT("foot_r") };
	const FName ToeJoints[2] = { TEXT("ball_l"), TEXT("ball_r") };
	const FName Knees[2] = { TEXT("calf_l"), TEXT("calf_r") };
	const FName Hips[2] = { TEXT("thigh_l"), TEXT("thigh_r") };

	/** Returns the distance from the hip to the ankle as a share of the leg's length. Side is an index into the names above. */
	float GetLegFold(const USkeletalMeshComponent* Body, const int32 Side)
	{
		if (!IsValid(Body))
		{
			return 0.f;
		}
		const FVector Hip = Body->GetSocketLocation(Hips[Side]);
		const FVector Knee = Body->GetSocketLocation(Knees[Side]);
		const FVector Ankle = Body->GetSocketLocation(Ankles[Side]);
		return FVector::Dist(Hip, Ankle) / FMath::Max(FVector::Dist(Hip, Knee) + FVector::Dist(Knee, Ankle), 1.0);
	}
}

void UEvacVisibleAnimInstance::FRefFeet::Read(const USkeletalMesh* InMesh)
{
	if (Mesh == InMesh || !IsValid(InMesh))
	{
		return;
	}
	Mesh = InMesh;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Foot[Side] = FTransform(InMesh->GetComposedRefPoseMatrix(EvacVisibleFeet::Ankles[Side]));
		Toes[Side] = FTransform(InMesh->GetComposedRefPoseMatrix(EvacVisibleFeet::ToeJoints[Side]));
	}
}

FEvacVisibleFoot UEvacVisibleAnimInstance::GetFootFor(const FFootBones& Body, const FFootBones& BodyRef, const FFootBones& OwnRef,
	const float ExtraSole)
{
	// The rotation from the flat pose is the same for both models, no matter how their bone axes are oriented.
	const FQuat FootTurn = Body.Ankle.GetRotation() * BodyRef.Ankle.GetRotation().Inverse();
	const FQuat ToesTurn = Body.Toes.GetRotation() * BodyRef.Toes.GetRotation().Inverse();
	// The extra sole goes between the toe joint and the ground under the toes.
	const FVector ToeJoint = Body.Toes.GetLocation() + ToesTurn.RotateVector(FVector(0.0, 0.0, ExtraSole));
	FEvacVisibleFoot Result;
	Result.Ankle = ToeJoint - FootTurn.RotateVector(OwnRef.Toes.GetLocation() - OwnRef.Ankle.GetLocation());
	Result.Foot = (FootTurn * OwnRef.Ankle.GetRotation()).Rotator();
	Result.Toes = (ToesTurn * OwnRef.Toes.GetRotation()).Rotator();
	return Result;
}

float UEvacVisibleAnimInstance::GetFeetWeightFor(const float Fold)
{
	// The weight goes from 0 to 1 between these two folds. The deepest crouch is just above the second one, and a body getting up
	// from the ground goes below the first.
	constexpr float Folded = 0.18f;
	constexpr float Free = 0.33f;
	return FMath::SmoothStep(Folded, Free, Fold);
}

void UEvacVisibleAnimInstance::NativeUpdateAnimation(const float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	BodyHandsAlpha = 0.f;
	BodyFeetAlpha = 0.f;
	const USkeletalMeshComponent* Visible = GetOwningComponent();
	const AActor* Owner = IsValid(Visible) ? Visible->GetOwner() : nullptr;
	const USkeletalMeshComponent* Body = nullptr;
	// A survivor in the menu scene has the same two meshes without being a character. Its body loops a recorded pose, so it
	// provides the weight of the hands itself.
	float MenuHandsWeight = -1.f;
	if (const AEvacCharacter* Character = Cast<AEvacCharacter>(Owner))
	{
		Body = Character->GetMesh();
	}
	else if (const AEvacMenuSurvivor* MenuSurvivor = Cast<AEvacMenuSurvivor>(Owner))
	{
		Body = MenuSurvivor->GetBody();
		MenuHandsWeight = MenuSurvivor->GetBodyHandsWeight();
	}
	if (!IsValid(Body) || Body == Visible)
	{
		return;
	}
	// The body is a tick prerequisite of the visible model, so its pose for this frame is ready.
	const FTransform& Component = Visible->GetComponentTransform();
	BodyLeftHand = Component.InverseTransformPosition(Body->GetSocketLocation(TEXT("hand_l")));
	BodyRightHand = Component.InverseTransformPosition(Body->GetSocketLocation(TEXT("hand_r")));

	BodyRef.Read(Body->GetSkeletalMeshAsset());
	OwnRef.Read(Visible->GetSkeletalMeshAsset());
	FEvacVisibleFoot Feet[2];
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FTransform Foot = Body->GetSocketTransform(EvacVisibleFeet::Ankles[Side]).GetRelativeTransform(Component);
		const FTransform Toes = Body->GetSocketTransform(EvacVisibleFeet::ToeJoints[Side]).GetRelativeTransform(Component);
		Feet[Side] = GetFootFor({ Foot, Toes }, { BodyRef.Foot[Side], BodyRef.Toes[Side] }, { OwnRef.Foot[Side], OwnRef.Toes[Side] },
			SoleLift);
	}
	BodyLeftFoot = Feet[0].Ankle;
	BodyLeftFootRotation = Feet[0].Foot;
	BodyLeftToesRotation = Feet[0].Toes;
	BodyRightFoot = Feet[1].Ankle;
	BodyRightFootRotation = Feet[1].Foot;
	BodyRightToesRotation = Feet[1].Toes;
	const float Fold = FMath::Min(EvacVisibleFeet::GetLegFold(Body, 0), EvacVisibleFeet::GetLegFold(Body, 1));
	BodyFeetAlpha = GetFeetWeightFor(Fold);

	if (const UEvacAnimInstance* BodyAnim = Cast<UEvacAnimInstance>(Body->GetAnimInstance()))
	{
		BodyHandsAlpha = FMath::Max(BodyAnim->GetLeftHandGripWeight(), BodyAnim->GetPushHandsWeight());
	}
	else if (MenuHandsWeight >= 0.f)
	{
		BodyHandsAlpha = MenuHandsWeight;
	}
}
