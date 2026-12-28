#include "Frontend/EvacMenuSurvivor.h"

#include "Animation/AnimSequenceBase.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Characters/EvacSurvivorLook.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "Evac.h"

AEvacMenuSurvivor::AEvacMenuSurvivor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// The mesh faces +Y and the actor faces +X, so the body is turned.
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->SetCastShadow(false);
	Body->SetVisibility(false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	VisibleMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("VisibleMesh"));
	VisibleMesh->SetupAttachment(Body);
	VisibleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisibleMesh->SetGenerateOverlapEvents(false);
	VisibleMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
}

void AEvacMenuSurvivor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Apply();
}

void AEvacMenuSurvivor::BeginPlay()
{
	Super::BeginPlay();
	if (!IsValid(Survivor) || !IsValid(BodyMesh))
	{
		UE_LOG(LogEvac, Warning, TEXT("Menu: %s cannot show a survivor: survivor %s, body mesh %s"), *GetName(), *GetNameSafe(Survivor),
			*GetNameSafe(BodyMesh));
	}
	// Repeated after OnConstruction because the weapons are not saved with the map.
	Apply();
}

float AEvacMenuSurvivor::GetBodyHandsWeight() const
{
	for (const FEvacMenuItem& Item : Items)
	{
		if (Item.bInHand && IsValid(Item.Weapon) && Item.Weapon->bTwoHanded)
		{
			return 1.f;
		}
	}
	return 0.f;
}

void AEvacMenuSurvivor::Apply()
{
	ApplyPose();
	GetLook().Dress();
	RefreshItems();
}

void AEvacMenuSurvivor::ApplyPose()
{
	Body->SetSkeletalMeshAsset(BodyMesh);
	Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	if (IsValid(Pose))
	{
		Body->OverrideAnimationData(Pose, /*bIsLooping=*/true, /*bIsPlaying=*/true, PoseStartTime, 1.f);
		Body->PlayAnimation(Pose, /*bLooping=*/true);
		Body->SetPosition(PoseStartTime, /*bFireNotifies=*/false);
	}
#if WITH_EDITOR
	// Play the pose in the editor viewport too, so survivors and cameras can be placed by eye.
	Body->SetUpdateAnimationInEditor(true);
	VisibleMesh->SetUpdateAnimationInEditor(true);
#endif
}

FEvacSurvivorLook AEvacMenuSurvivor::GetLook() const
{
	FEvacSurvivorLook Look;
	Look.Body = Body;
	Look.VisibleMesh = VisibleMesh;
	Look.Survivor = Survivor;
	return Look;
}

void AEvacMenuSurvivor::RefreshItems()
{
	for (UMeshComponent* Visual : ItemVisuals)
	{
		if (IsValid(Visual))
		{
			Visual->DestroyComponent();
		}
	}
	ItemVisuals.Reset();
	const FEvacSurvivorLook Look = GetLook();
	for (const FEvacMenuItem& Item : Items)
	{
		const FEvacHolster* Holster = IsValid(Survivor) ? Survivor->FindHolster(Item.Weapon) : nullptr;
		// As in the game, a stowed weapon without a holster on the body is not drawn.
		if (!IsValid(Survivor) || !IsValid(Item.Weapon) || (!Item.bInHand && Holster == nullptr))
		{
			continue;
		}
		UMeshComponent* Visual = FEvacSurvivorLook::CreateWeaponVisual(this, Item.Weapon);
		if (Item.bInHand)
		{
			Look.AttachWeaponToHand(Visual, Item.Weapon);
		}
		else
		{
			Look.AttachWeaponToHolster(Visual, Item.Weapon, *Holster);
		}
		ItemVisuals.Add(Visual);
	}
}
