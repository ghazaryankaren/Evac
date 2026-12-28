#include "Equipment/EvacWeaponPickup.h"

#include "Characters/EvacSurvivorCharacter.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Equipment/EvacAmmoPickup.h"
#include "Equipment/EvacEquipmentComponent.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "Evac.h"
#include "EvacGameMode.h"
#include "EvacUIText.h"
#include "EvacWorldHelpers.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Net/UnrealNetwork.h"

namespace EvacWeaponDrop
{
	constexpr float Gravity = 980.f;
	constexpr float MinDuration = 0.25f;
	constexpr float MaxDuration = 0.9f;

	/** How far down to search for the floor, cm. */
	constexpr float FloorSearch = 600.f;

	/** Height of a lying weapon's lowest point above the floor, cm. */
	constexpr float RestLift = 0.3f;

	/** The search for the floor starts this far above the hand or the middle of the body, whichever is higher, cm. */
	constexpr float SearchLift = 20.f;

	/** If there is no floor in reach, the weapon lies this far below the hand, cm. */
	constexpr float NoFloorDrop = 90.f;

	/** The weapon lies in the plane of a floor flatter than this, given as the Z of its normal. */
	constexpr float FlattestFloor = 0.7f;

	/** Height of the prompt above the weapon, cm. Low, so that visibility checks hit the weapon. */
	constexpr float PromptHeight = 10.f;

	/**
	 * Gives a pickup mesh query-only collision: traces hit it, because the prompt checks for that, while people, vehicles and the
	 * camera pass through it.
	 */
	void SetUpMesh(UMeshComponent* Mesh, USceneComponent* Parent)
	{
		if (!IsValid(Mesh))
		{
			return;
		}
		Mesh->SetupAttachment(Parent);
		Mesh->SetCollisionProfileName(TEXT("IgnoreOnlyPawn"));
		Mesh->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Mesh->SetCanEverAffectNavigation(false);
	}

	/** In the mesh's own space. Invalid for a null mesh. */
	FBox GetMeshBox(const UEvacWeaponDefinition* Weapon)
	{
		if (!IsValid(Weapon))
		{
			return FBox(ForceInit);
		}
		if (const UStaticMesh* Static = Cast<UStaticMesh>(Weapon->Mesh))
		{
			return Static->GetBoundingBox();
		}
		if (const USkeletalMesh* Skeletal = Cast<USkeletalMesh>(Weapon->Mesh))
		{
			// The bounds of the reference pose, which is what the pickup shows.
			return Skeletal->GetImportedBounds().GetBox();
		}
		return FBox(ForceInit);
	}

	/** Returns 0 to 2, the first of equal sides. */
	int32 GetLongestAxis(const FVector& Size)
	{
		if (Size.X >= Size.Y && Size.X >= Size.Z)
		{
			return 0;
		}
		return Size.Y >= Size.Z ? 1 : 2;
	}

	/**
	 * How a weapon lies on the floor, relative to the pickup, whose Z axis is the floor's normal: on its flattest side, long axis
	 * along the pickup's X, centered, lowest point on the floor. The rotation only swaps axes, so the rotated box stays exact and
	 * the same asset lies the same way on every machine.
	 */
	FTransform GetRestOffset(const UEvacWeaponDefinition* Weapon)
	{
		if (!IsValid(Weapon))
		{
			return FTransform::Identity;
		}
		const FBox Box = GetMeshBox(Weapon);
		if (!Box.IsValid)
		{
			return Weapon->FloorOffset;
		}
		const FVector Size = Box.GetSize();
		const int32 Long = GetLongestAxis(Size);
		// The thinner of the other two axes.
		constexpr int32 NumAxes = 3;
		int32 Thin = (Long + 1) % NumAxes;
		const int32 Other = (Long + 2) % NumAxes;
		if (Size[Other] < Size[Thin])
		{
			Thin = Other;
		}
		FVector LongAxis = FVector::ZeroVector;
		FVector ThinAxis = FVector::ZeroVector;
		LongAxis[Long] = 1.f;
		ThinAxis[Thin] = 1.f;
		const FQuat Turn = FRotationMatrix::MakeFromXZ(LongAxis, ThinAxis).ToQuat().Inverse();
		const FBox Turned = Box.TransformBy(FTransform(Turn));
		const FVector Center = Turned.GetCenter();
		return FTransform(Turn, FVector(-Center.X, -Center.Y, RestLift - Turned.Min.Z));
	}

	/**
	 * Finds the first surface under InStart, world space, that is not a character, a vehicle or a pickup. A channel query skips
	 * anything that only overlaps, so trigger volumes do not count. Complex collision handles steps and rubble.
	 */
	bool FindFloor(const UWorld* InWorld, const FVector& InStart, const AActor* InIgnore, FHitResult& OutHit)
	{
		if (!IsValid(InWorld))
		{
			return false;
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacWeaponDrop), /*bInTraceComplex=*/true, InIgnore);
		const FVector End = InStart - FVector(0.f, 0.f, FloorSearch);
		// Each pass ignores one more character, vehicle or pickup.
		constexpr int32 MaxPasses = 8;
		for (int32 Pass = 0; Pass < MaxPasses; ++Pass)
		{
			if (!InWorld->LineTraceSingleByChannel(OutHit, InStart, End, ECC_WorldStatic, Params))
			{
				return false;
			}
			const AActor* Actor = OutHit.GetActor();
			const UPrimitiveComponent* Component = OutHit.GetComponent();
			const ECollisionChannel Type = IsValid(Component) ? Component->GetCollisionObjectType() : ECC_WorldStatic;
			if (Type != ECC_Pawn
				&& Type != ECC_PhysicsBody
				&& Type != ECC_Vehicle
				&& !IsValid(Cast<APawn>(Actor))
				&& !IsValid(Cast<AEvacWeaponPickup>(Actor))
				&& !IsValid(Cast<AEvacAmmoPickup>(Actor)))
			{
				return true;
			}
			Params.AddIgnoredActor(Actor);
		}
		return false;
	}
}

AEvacWeaponPickup::AEvacWeaponPickup()
{
	bReplicates = true;
	NetDormancy = DORM_Initial;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	StaticMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StaticMesh"));
	EvacWeaponDrop::SetUpMesh(StaticMesh, GetRootComponent());
	SkeletalMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("SkeletalMesh"));
	EvacWeaponDrop::SetUpMesh(SkeletalMesh, GetRootComponent());

	Interactable = CreateDefaultSubobject<UEvacInteractableComponent>(TEXT("Interactable"));
	Interactable->SetupAttachment(GetRootComponent());
	Interactable->SetRelativeLocation(FVector(0.f, 0.f, EvacWeaponDrop::PromptHeight));
	// Capturing "this" is safe: the interactables are the pickup's own components and are destroyed with it.
	Interactable->SetUseCondition([this](const AEvacSurvivorCharacter* Character)
	{
		return CanTakeWeapon(Character);
	});
	Interactable->SetActionOverride([this](const AEvacSurvivorCharacter* Character)
	{
		return GetSwapText(Character);
	});

	AmmoInteractable = CreateDefaultSubobject<UEvacInteractableComponent>(TEXT("AmmoInteractable"));
	AmmoInteractable->SetupAttachment(GetRootComponent());
	AmmoInteractable->SetRelativeLocation(FVector(0.f, 0.f, EvacWeaponDrop::PromptHeight));
	AmmoInteractable->SetUseCondition([this](const AEvacSurvivorCharacter* Character)
	{
		return CanTakeAmmo(Character);
	});
	// With full spare rounds the prompt says so instead of disappearing.
	AmmoInteractable->SetRefusalText([this](const AEvacSurvivorCharacter* Character) -> FText
	{
		bool bFull = false;
		const bool bNoRoom = HasRoundsFor(Character, bFull) && bFull;
		return bNoRoom ? UE_EVAC_UI_TEXT("Prompt.AmmoFull") : FText::GetEmpty();
	});
}

void AEvacWeaponPickup::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEvacWeaponPickup, Weapon);
	DOREPLIFETIME(AEvacWeaponPickup, LootRounds);
	DOREPLIFETIME(AEvacWeaponPickup, Drop);
}

AEvacWeaponPickup* AEvacWeaponPickup::DropWeapon(UWorld* World, const UEvacWeaponDefinition* Weapon, const FTransform& From,
	const AActor* Ignore, const FEvacWeaponRounds& Rounds)
{
	if (!IsValid(World) || !IsValid(Weapon) || World->GetNetMode() == NM_Client)
	{
		return nullptr;
	}

	// Walls, floors and props count as the floor; characters, pickups and vehicles do not, so a weapon dropped by a vehicle lies
	// under it instead of on its roof. The search never starts below the floor that the body stands on.
	const FVector Hand = From.GetLocation();
	const double BodyHeight = IsValid(Ignore) ? Ignore->GetActorLocation().Z : Hand.Z;
	const float Top = FMath::Max(Hand.Z, BodyHeight) + EvacWeaponDrop::SearchLift;
	FVector Floor = Hand - FVector(0.f, 0.f, EvacWeaponDrop::NoFloorDrop);
	FVector Up = FVector::UpVector;
	FHitResult Hit;
	if (EvacWeaponDrop::FindFloor(World, FVector(Hand.X, Hand.Y, Top), Ignore, Hit))
	{
		Floor = Hit.ImpactPoint;
		// Follow the plane of a walkable floor, otherwise stay level.
		if (Hit.ImpactNormal.Z >= EvacWeaponDrop::FlattestFloor)
		{
			Up = Hit.ImpactNormal;
		}
	}

	// The weapon lies flat on the floor, and its long axis keeps the heading it had in the hand.
	const FTransform Rest = EvacWeaponDrop::GetRestOffset(Weapon);
	FVector Heading = From.TransformVectorNoScale(Rest.GetRotation().Inverse().RotateVector(FVector::ForwardVector)).GetSafeNormal2D();
	if (Heading.IsNearlyZero())
	{
		Heading = FRotator(0.f, From.Rotator().Yaw, 0.f).Vector();
	}
	const FTransform Place(FRotationMatrix::MakeFromZX(Up, Heading).ToQuat(), Floor);
	AEvacWeaponPickup* Pickup = World->SpawnActorDeferred<AEvacWeaponPickup>(AEvacWeaponPickup::StaticClass(), Place, nullptr,
		nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!IsValid(Pickup))
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: no pickup could be spawned for %s at %s, the weapon and its %d rounds are lost"),
			*GetNameSafe(Ignore), *Weapon->GetName(), *Floor.ToCompactString(), Rounds.GetTotal());
		return nullptr;
	}
	Pickup->Weapon = Weapon;
	Pickup->LootRounds = Weapon->IsFirearm() ? Rounds.GetTotal() : 0;
	Pickup->LootMagazine = Weapon->IsFirearm() ? Rounds.Magazine : 0;
	Pickup->Drop.From = From;
	Pickup->Drop.StartTime = UE::Evac::GetServerTime(World);
	Pickup->Drop.bActive = true;
	Pickup->FinishSpawning(Place);
	// Clients still receive it once, and the fall needs no more than that: each machine computes it from Drop.
	Pickup->SetNetDormancy(DORM_DormantAll);
	return Pickup;
}

void AEvacWeaponPickup::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// Shows the weapon to the level designer while placing it.
	ApplyWeapon();
}

void AEvacWeaponPickup::BeginPlay()
{
	Super::BeginPlay();
	ApplyWeapon();
	if (HasAuthority())
	{
		Interactable->OnInteractionCompleted.AddDynamic(this, &AEvacWeaponPickup::OnInteractionCompleted);
		AmmoInteractable->OnInteractionCompleted.AddDynamic(this, &AEvacWeaponPickup::OnAmmoTaken);
	}
	UpdateDrop();
}

bool AEvacWeaponPickup::IsLootFirearm() const
{
	return LootRounds >= 0 && IsValid(Weapon) && Weapon->Slot == EEvacWeaponSlot::Firearm;
}

bool AEvacWeaponPickup::CanTakeWeapon(const AEvacSurvivorCharacter* Character) const
{
	const UEvacEquipmentComponent* Equipment = IsValid(Character) ? Character->GetEquipment() : nullptr;
	int32 Place = INDEX_NONE;
	return IsValid(Equipment) && Equipment->ChooseHowToTake(Weapon, Place) != EEvacTake::Refused;
}

bool AEvacWeaponPickup::HasRoundsFor(const AEvacSurvivorCharacter* InCharacter, bool& bOutFull) const
{
	bOutFull = false;
	const UEvacEquipmentComponent* Equipment = IsValid(InCharacter) ? InCharacter->GetEquipment() : nullptr;
	if (!IsValid(Equipment) || !IsLootFirearm() || LootRounds <= 0 || Equipment->FindPlace(Weapon) == INDEX_NONE)
	{
		return false;
	}
	const FEvacInventory Inventory = Equipment->GetInventory();
	const int32 Limit = FEvacInventoryRules::GetSpareLimit(Inventory, Weapon->AmmoType);
	bOutFull = FEvacInventoryRules::GetSpare(Inventory, Weapon->AmmoType) >= Limit;
	return true;
}

bool AEvacWeaponPickup::CanTakeAmmo(const AEvacSurvivorCharacter* Character) const
{
	bool bFull = false;
	return HasRoundsFor(Character, bFull) && !bFull;
}

FText AEvacWeaponPickup::GetSwapText(const AEvacSurvivorCharacter* Character) const
{
	const UEvacEquipmentComponent* Equipment = IsValid(Character) ? Character->GetEquipment() : nullptr;
	int32 Place = INDEX_NONE;
	const bool bSwaps = IsValid(Equipment) && Equipment->ChooseHowToTake(Weapon, Place) == EEvacTake::Swap;
	const UEvacWeaponDefinition* Old = bSwaps ? Equipment->GetWeaponAt(Place) : nullptr;
	if (!IsValid(Old))
	{
		return FText::GetEmpty();
	}
	FFormatNamedArguments Arguments;
	Arguments.Add(TEXT("Old"), Old->DisplayName);
	Arguments.Add(TEXT("New"), Weapon->DisplayName);
	return FText::Format(UE_EVAC_UI_TEXT("Prompt.SwapWeapon"), Arguments);
}

void AEvacWeaponPickup::OnInteractionCompleted(AEvacSurvivorCharacter* Character)
{
	UEvacEquipmentComponent* Equipment = IsValid(Character) ? Character->GetEquipment() : nullptr;
	// A dropped firearm comes with the rounds it had, one placed by the level designer with those of a new weapon. A weapon that
	// this one replaced has dropped as its own pickup, so nothing stays here.
	if (!IsValid(Equipment) || !IsValid(Weapon))
	{
		return;
	}
	FEvacWeaponRounds Rounds = FEvacInventoryRules::MakeNewRounds(Weapon);
	if (LootRounds >= 0)
	{
		Rounds.Magazine = LootMagazine;
		Rounds.Spare = LootRounds - LootMagazine;
	}
	int32 SpareLeft = 0;
	if (Equipment->TakeFromFloor(Weapon, Rounds, SpareLeft))
	{
		UE_LOG(LogEvac, Log, TEXT("%s took %s from the floor (%d rounds, %d of them in the magazine, %d did not fit)"),
			*Character->GetName(), *Weapon->GetName(), Rounds.GetTotal(), Rounds.Magazine, SpareLeft);
		if (AEvacGameMode* GameMode = GetWorld()->GetAuthGameMode<AEvacGameMode>())
		{
			GameMode->OnWeaponTaken();
		}
		if (SpareLeft > 0)
		{
			// The rounds that did not fit stay on the floor in a weapon of the same kind. The survivor carries this firearm now,
			// so it only gives rounds, like one dropped by an enemy, see OnAmmoTaken.
			FlushNetDormancy();
			LootRounds = SpareLeft;
			LootMagazine = 0;
			ForceNetUpdate();
			ApplyWeapon();
			return;
		}
		Destroy();
	}
}

void AEvacWeaponPickup::OnAmmoTaken(AEvacSurvivorCharacter* Character)
{
	if (!CanTakeAmmo(Character))
	{
		return;
	}
	// Anything that did not fit stays in the weapon on the floor.
	FlushNetDormancy();
	const int32 RoundsBefore = LootRounds;
	LootRounds = Character->GetEquipment()->TakeSpareRounds(Weapon, LootRounds);
	UE_LOG(LogEvac, Log, TEXT("%s took %d rounds out of %s on the floor, %d left in it"), *Character->GetName(), RoundsBefore - LootRounds,
		*Weapon->GetName(), LootRounds);
	// Spare rounds go first, and those in the magazine last.
	LootMagazine = FMath::Min(LootMagazine, LootRounds);
	if (LootRounds <= 0)
	{
		Destroy();
		return;
	}
	ForceNetUpdate();
	ApplyWeapon();
}

void AEvacWeaponPickup::OnRep_Weapon()
{
	ApplyWeapon();
}

void AEvacWeaponPickup::OnRep_LootRounds()
{
	ApplyWeapon();
}

void AEvacWeaponPickup::OnRep_Drop()
{
	UpdateDrop();
}

UMeshComponent* AEvacWeaponPickup::GetShownMesh() const
{
	const bool bSkeletal = IsValid(Weapon) && Weapon->HasSkeletalMesh();
	return bSkeletal ? static_cast<UMeshComponent*>(SkeletalMesh) : static_cast<UMeshComponent*>(StaticMesh);
}

void AEvacWeaponPickup::ApplyWeapon()
{
	const bool bSkeletal = IsValid(Weapon) && Weapon->HasSkeletalMesh();
	const FTransform Offset = IsValid(Weapon) ? EvacWeaponDrop::GetRestOffset(Weapon) : FTransform::Identity;

	const bool bStatic = IsValid(Weapon) && !bSkeletal;
	StaticMesh->SetStaticMesh(bStatic ? Cast<UStaticMesh>(Weapon->Mesh) : nullptr);
	StaticMesh->SetRelativeTransform(Offset);
	SkeletalMesh->SetSkeletalMeshAsset(bSkeletal ? Cast<USkeletalMesh>(Weapon->Mesh) : nullptr);
	SkeletalMesh->SetRelativeTransform(Offset);

	// The interaction comes from the weapon, and so does the one for a dropped firearm's rounds.
	Interactable->SetDefinition(IsValid(Weapon) ? Weapon->PickupInteraction : nullptr);
	AmmoInteractable->SetDefinition(IsLootFirearm() ? Weapon->LootAmmoInteraction.Get() : nullptr);

	// Keeps the mesh on its way down if it is still falling.
	UpdateDrop();
}

void AEvacWeaponPickup::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateDrop();
}

void AEvacWeaponPickup::UpdateDrop()
{
	UMeshComponent* Mesh = GetShownMesh();
	const UWorld* World = GetWorld();
	const bool bInGame = IsValid(World) && World->IsGameWorld();
	if (!Drop.bActive || !IsValid(Weapon) || !IsValid(Mesh) || !bInGame)
	{
		SetActorTickEnabled(false);
		return;
	}

	// Move from the hand to the resting place on the floor. The height falls with the square of time, and the weapon turns to lie
	// flat.
	const FTransform Rest = EvacWeaponDrop::GetRestOffset(Weapon);
	const FTransform To = Rest * GetActorTransform();
	const float Height = FMath::Max(0.f, Drop.From.GetLocation().Z - To.GetLocation().Z);
	const float FallTime = FMath::Sqrt(2.f * Height / EvacWeaponDrop::Gravity);
	const float Duration = FMath::Clamp(FallTime, EvacWeaponDrop::MinDuration, EvacWeaponDrop::MaxDuration);
	const float Elapsed = static_cast<float>(UE::Evac::GetServerTime(World) - Drop.StartTime);
	if (Elapsed >= Duration)
	{
		Mesh->SetRelativeTransform(Rest);
		SetActorTickEnabled(false);
		return;
	}
	const float Alpha = FMath::Clamp(Elapsed / Duration, 0.f, 1.f);
	FVector Location = FMath::Lerp(Drop.From.GetLocation(), To.GetLocation(), Alpha);
	Location.Z = FMath::Lerp(Drop.From.GetLocation().Z, To.GetLocation().Z, Alpha * Alpha);
	const FQuat Rotation = FQuat::Slerp(Drop.From.GetRotation(), To.GetRotation(), Alpha);
	Mesh->SetWorldTransform(FTransform(Rotation, Location, To.GetScale3D()));
	SetActorTickEnabled(true);
}
