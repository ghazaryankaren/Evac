#include "Characters/EvacSurvivorLook.h"

#include "Animation/AnimInstance.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "Evac.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

void FEvacSurvivorLook::Dress() const
{
	if (!IsValid(Body) || !IsValid(VisibleMesh))
	{
		return;
	}
	if (!IsValid(Survivor))
	{
		VisibleMesh->SetSkeletalMeshAsset(nullptr);
		return;
	}

	VisibleMesh->SetSkeletalMeshAsset(Survivor->VisibleMesh);
	VisibleMesh->EmptyOverrideMaterials();
	for (const TPair<FName, TObjectPtr<UMaterialInterface>>& Slot : Survivor->OutfitMaterials)
	{
		const int32 MaterialIndex = VisibleMesh->GetMaterialIndex(Slot.Key);
		if (MaterialIndex != INDEX_NONE)
		{
			VisibleMesh->SetMaterial(MaterialIndex, Slot.Value);
		}
		else
		{
			UE_LOG(LogEvac, Warning, TEXT("%s: outfit slot %s is not on mesh %s."), *GetNameSafe(Survivor), *Slot.Key.ToString(),
				*GetNameSafe(Survivor->VisibleMesh));
		}
	}

	if (IsValid(Survivor->VisibleMeshAnimClass))
	{
		// A model with other proportions retargets the body's pose through its own animation blueprint.
		VisibleMesh->SetLeaderPoseComponent(nullptr);
		VisibleMesh->bUseBoundsFromLeaderPoseComponent = false;
		VisibleMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		VisibleMesh->SetAnimInstanceClass(Survivor->VisibleMeshAnimClass);
		// The retarget needs the finished pose of this frame. Without this order the visible mesh sometimes ticks first, takes
		// the previous frame's pose and jitters.
		VisibleMesh->AddTickPrerequisiteComponent(Body);
	}
	else
	{
		// A model with the same skeleton and proportions copies the bones of the body directly.
		VisibleMesh->SetAnimInstanceClass(nullptr);
		VisibleMesh->bUseBoundsFromLeaderPoseComponent = true;
		VisibleMesh->SetLeaderPoseComponent(Body);
	}
}

void FEvacSurvivorLook::AttachToHand(USceneComponent* Item, const FName Socket, const FTransform& Offset) const
{
	if (!IsValid(Item) || !IsValid(Body))
	{
		return;
	}
	const bool bOnVisibleHand = IsValid(Survivor)
		&& Survivor->bHeldItemsOnVisibleHand
		&& IsValid(VisibleMesh)
		&& IsValid(VisibleMesh->GetSkeletalMeshAsset())
		&& VisibleMesh->DoesSocketExist(Socket);
	Item->AttachToComponent(bOnVisibleHand ? VisibleMesh : Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
	Item->SetRelativeTransform(bOnVisibleHand ? Offset * Survivor->VisibleHandCorrection : Offset);
}

void FEvacSurvivorLook::AttachWeaponToHand(UMeshComponent* Visual, const UEvacWeaponDefinition* Weapon) const
{
	if (!IsValid(Visual) || !IsValid(Weapon) || !IsValid(Body))
	{
		return;
	}
	if (!Weapon->bTwoHanded)
	{
		AttachToHand(Visual, Weapon->HandSocket, Weapon->HandOffset);
		return;
	}
	// A two-handed gun stays on the body's hand for every survivor, because the left-hand IK holds it there.
	Visual->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Weapon->HandSocket);
	Visual->SetRelativeTransform(Weapon->HandOffset);
}

void FEvacSurvivorLook::AttachWeaponToHolster(UMeshComponent* Visual, const UEvacWeaponDefinition* Weapon,
	const FEvacHolster& Holster) const
{
	if (!IsValid(Visual) || !IsValid(Weapon) || !IsValid(VisibleMesh))
	{
		return;
	}
	Visual->AttachToComponent(VisibleMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Holster.Socket);
	// The weapon's own placement first, then the survivor's holster offset in the socket's space.
	Visual->SetRelativeTransform(Weapon->HolsterOffset * Holster.Offset);
}

UMeshComponent* FEvacSurvivorLook::CreateWeaponVisual(AActor* Owner, const UEvacWeaponDefinition* Weapon)
{
	if (!IsValid(Owner) || !IsValid(Weapon))
	{
		return nullptr;
	}
	const UClass* Kind = Weapon->HasSkeletalMesh() ? USkeletalMeshComponent::StaticClass() : UStaticMeshComponent::StaticClass();
	UMeshComponent* Visual = NewObject<UMeshComponent>(Owner, Kind, NAME_None, RF_Transient);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetGenerateOverlapEvents(false);
	SetWeaponMesh(Visual, Weapon);
	Visual->RegisterComponent();
	return Visual;
}

void FEvacSurvivorLook::SetWeaponMesh(UMeshComponent* Visual, const UEvacWeaponDefinition* Weapon)
{
	if (!IsValid(Weapon))
	{
		return;
	}
	if (USkeletalMeshComponent* Skeletal = Cast<USkeletalMeshComponent>(Visual))
	{
		Skeletal->SetSkeletalMeshAsset(Cast<USkeletalMesh>(Weapon->Mesh));
	}
	else if (UStaticMeshComponent* Static = Cast<UStaticMeshComponent>(Visual))
	{
		Static->SetStaticMesh(Cast<UStaticMesh>(Weapon->Mesh));
	}
}
