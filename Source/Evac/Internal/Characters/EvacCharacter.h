#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "Combat/EvacCombatTypes.h"
#include "GameFramework/Character.h"
#include "GameplayEffectTypes.h"
#include "GenericTeamAgentInterface.h"
#include "Net/EvacPackedAcceleration.h"
#include "Perception/AISightTargetInterface.h"
#include "EvacCharacter.generated.h"

class AActor;
class AController;
class UAbilitySystemComponent;
class UAnimInstance;
class UAnimMontage;
class UEvacAIDefinition;
class UEvacEquipmentComponent;
class UEvacFootstepComponent;
class UEvacHealthSet;
class UEvacHitPhysicsComponent;
class UEvacMovementComponent;
class UEvacRagdollComponent;
class UEvacSurvivorDefinition;
class UGameplayAbility;
class UPrimitiveComponent;
class USkeletalMeshComponent;
struct FEvacSurvivorLook;
struct FGameplayEffectSpec;

/**
 * The last hit taken, replicated so that every machine plays the reaction. Directions and locations are quantized, because only
 * the look of the reaction depends on them.
 */
USTRUCT()
struct FEvacHitReaction
{
	GENERATED_BODY()

	/** Server time of the hit, s. Also makes two equal hits in a row replicate. */
	UPROPERTY()
	float Time = 0.f;

	/** From the character toward the source of the hit, world space. */
	UPROPERTY()
	FVector_NetQuantizeNormal FromDirection = FVector::ForwardVector;

	/** Where the hit landed, in the character's local space. */
	UPROPERTY()
	FVector_NetQuantize LocalPoint = FVector::ZeroVector;

	/** The direction in which the hit was traveling, world space. */
	UPROPERTY()
	FVector_NetQuantizeNormal Flight = FVector::ForwardVector;

	/** How hard the hit pushes the body, as a percentage of a rifle bullet's push. */
	UPROPERTY()
	uint8 Push = 100;
};

/**
 * What survivors and enemies have in common: the body and its look, health, the weapon in hand, and going down. What is specific
 * to one of them is in AEvacSurvivorCharacter or AEvacEnemyCharacter.
 *
 * The character has two meshes. The character mesh is a hidden body on the Manny skeleton where all animation runs, and the
 * visible mesh copies or retargets its pose. A data asset set by the server says whose body it is.
 */
UCLASS(Abstract)
class AEvacCharacter : public ACharacter, public IAbilitySystemInterface, public IGenericTeamAgentInterface, public IAISightTargetInterface
{
	GENERATED_BODY()

public:
	explicit AEvacCharacter(const FObjectInitializer& ObjectInitializer);

	virtual void PostInitializeComponents() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreReplication(IRepChangedPropertyTracker& ChangedPropertyTracker) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void UnPossessed() override;
	virtual void OnRep_Controller() override;
	virtual void Tick(const float DeltaSeconds) override;

	//~ IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	/** Never null. */
	UEvacMovementComponent* GetEvacMovement() const;

	UEvacEquipmentComponent* GetEquipment() const
	{
		return Equipment;
	}

	/** A body that went down in midair comes to rest once it reaches the ground. */
	virtual void Landed(const FHitResult& Hit) override;

	/** Whether the character aims down the sights. Only survivors do. */
	virtual bool IsAimingDownSights() const
	{
		return false;
	}

	/** Returns where the player's shots start as the server sees it: where the camera's line of sight passes the body. */
	FVector GetShotOrigin() const;

	/**
	 * Returns the point under the crosshair where a shot would stop. The barrel is turned toward it, because the camera is to the
	 * side of the shooter. Returns false without a firearm in hand.
	 */
	bool TryGetAimPoint(FVector& OutPoint) const
	{
		OutPoint = AimPoint;
		return bHasAimPoint;
	}

	/**
	 * Whether something solid is where the barrel of the gun in hand would be. The gun is then held up, and a player cannot fire.
	 * AI only holds the gun up. Every machine checks this on its own.
	 */
	UFUNCTION(BlueprintPure, Category = "Evac|Aiming")
	bool IsGunBlocked() const
	{
		return bGunBlocked;
	}

	/** Returns the half-angle of the next shot's spread, degrees. AI adds the error from its data. */
	virtual float GetShotSpread() const;

	/** Whether the character may crouch now, which takes being alive and on foot. */
	virtual bool CanCrouch() const override;

	/** Returns the side to which the character leans out from cover: -1 left, 1 right, 0 upright. Only survivors lean. */
	virtual int32 GetLean() const
	{
		return 0;
	}

	/** Returns where the view and the shots pass the body at a lean, -1 to 1, ignoring walls. */
	FVector GetPeekPoint(const int32 Lean) const;

	/** Returns how far to the side of the body the camera and the shots are at a lean, cm. Positive is to the right. */
	float GetShoulderFor(const int32 Lean) const;

	/** Returns how high above the center of the capsule the camera and the shots pass the body in this stance, cm. */
	float GetShoulderHeight() const
	{
		return bIsCrouched ? CrouchedShoulderHeight : ShoulderHeight;
	}

	/** Hides this body and what it holds from the local player, or shows them again. The shadow stays. */
	void SetHiddenFromCamera(const bool bHide);

	bool IsHiddenFromCamera() const
	{
		return bHiddenFromCamera;
	}

	/** Restores the body's default collision after a ragdoll or a physics hit changed it. */
	void ResetBodyCollision();

	/** Ends a crouch at once on this machine. For going down, taking a seat and getting up. */
	void StandUpNow();

	/** Turns this character into another survivor. Clients follow through replication. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Evac|Survivor")
	void SetSurvivor(const UEvacSurvivorDefinition* NewSurvivor);

	UFUNCTION(BlueprintPure, Category = "Evac|Survivor")
	const UEvacSurvivorDefinition* GetSurvivor() const
	{
		return Survivor;
	}

	USkeletalMeshComponent* GetVisibleMesh() const
	{
		return VisibleMesh;
	}

	/** What dresses the character and attaches things to it. Do not store the result, see FEvacSurvivorLook. */
	FEvacSurvivorLook GetLook() const;

	// Combat.

	UFUNCTION(BlueprintPure, Category = "Evac|Combat")
	EEvacTeam GetTeam() const
	{
		return Team;
	}

	virtual FGenericTeamId GetGenericTeamId() const override
	{
		return FGenericTeamId(static_cast<uint8>(Team));
	}

	/** Whether the character crouches with their head down, so that a waist-high wall hides them. Only survivors crouch. */
	virtual bool IsHeadDown() const
	{
		return false;
	}

	/** Returns the points where enemies look for this character and shoot at them. A clear line to any one of them is enough. */
	void GetSightPoints(TArray<FVector, TInlineAllocator<2>>& OutPoints) const;

	/**
	 * AI sight sees the character when one of the sight points is in clear view. The character's own vehicle does not hide
	 * them.
	 */
	virtual UAISense_Sight::EVisibilityResult CanBeSeenFrom(const FCanBeSeenFromContext& Context, FVector& OutSeenLocation,
		int32& OutNumberOfLoSChecksPerformed, int32& OutNumberOfAsyncLosCheckRequested, float& OutSightStrength,
		int32* UserData = nullptr, const FOnPendingVisibilityQueryProcessedDelegate* Delegate = nullptr) override;

	/** Returns the data that an AI controller uses to drive this character, the enemy's or the bot's. Null for a player. */
	virtual const UEvacAIDefinition* GetAIDefinition() const
	{
		return nullptr;
	}

	/** Whether that data exists. The bot's stays on the server, so a client knows it only for the enemies. */
	bool HasAIDefinition() const;

	/** Whether the character is dead or, for a survivor, down. */
	UFUNCTION(BlueprintPure, Category = "Evac|Combat")
	bool IsDead() const
	{
		return bDead;
	}

	const UEvacHealthSet* GetHealthSet() const
	{
		return HealthSet;
	}

	UEvacRagdollComponent* GetRagdoll() const
	{
		return Ragdoll;
	}

	UEvacHitPhysicsComponent* GetHitPhysics() const
	{
		return HitPhysics;
	}

	/** Whether the character is getting up from the ground. They cannot move until the montage ends. */
	virtual bool IsGettingUp() const
	{
		return false;
	}

	/** Whether the character sits in a vehicle or in the helicopter. */
	bool IsInVehicle() const;

	/** Whether the character sits where nobody can see or hurt them, see IEvacRideable. */
	bool IsInClosedCabin() const;

	/** Returns the vehicle or the helicopter in which the character sits, null on foot. */
	virtual AActor* GetCurrentVehicle() const
	{
		return nullptr;
	}

	/** Whether the hands are free for a weapon: the character is not dead or seated and carries nothing. */
	virtual bool HasFreeHands() const
	{
		return !IsDead() && !IsInVehicle();
	}

	/** Ends any swing, burst, reload or aim in progress, because the weapon leaves the hand. For the server and the owner. */
	void CancelWeaponAbilities();

	/** Broadcast on every machine, once the movement, the collision and the pose match IsDead. */
	FSimpleMulticastDelegate OnDownChanged;

	/** Broadcast on every machine, once the character looks like GetSurvivor. */
	FSimpleMulticastDelegate OnSurvivorChanged;

	/** Broadcast on every machine, see IsGunBlocked. */
	FSimpleMulticastDelegate OnGunBlockedChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Server only, called once. Grants the abilities of this kind of character. */
	virtual void GrantAbilities();

	/** Server only. Called before the health is set, because the role's definition decides how much there is. */
	virtual void ApplyRoleDefinition()
	{
	}

	/** Server only. Takes health and max health from the survivor's data. */
	virtual void InitHealth();

	/** Server only. Called when a hit lands. From is where it came from, world space. */
	virtual void NotifyHurt(const FVector& From)
	{
	}

	/** Server only. Called at zero health, while the hands still hold whatever they held. */
	virtual void NotifyGoingDown()
	{
	}

	/** Server only. Called once the body goes down. Killer may be null. */
	virtual void NotifyDied(AActor* Killer)
	{
	}

	/**
	 * Whether the server lays the ragdoll down in the same pose on every machine once it is still. For characters who can get up
	 * again.
	 */
	virtual bool ShouldLayDownOnDeath() const
	{
		return false;
	}

	/** Makes the movement, the collision, the input and the pose match IsDead. Runs on every machine. */
	virtual void ApplyDeadState();

	/** The part of ApplyDeadState for going down, as a ragdoll or with the death montage. Both parameters may be null. */
	virtual void GoDown(UAnimInstance* BodyAnimation, UAnimMontage* DeathMontage);

	/** The part of ApplyDeadState for coming back. Both parameters may be null. */
	virtual void ComeBack(UAnimInstance* BodyAnimation, UAnimMontage* DeathMontage);

	/** Whether the last hit, which for a dead character is the deadly one, is news. */
	bool WasHitJustNow() const;

	/** Whether a hit montage may interrupt what the body plays now. */
	virtual bool CanPlayHitMontage() const
	{
		return true;
	}

	/** Adds what the character carries in front of the gun, which must not count as a wall. */
	virtual void AddGunRoomIgnoredActors(FCollisionQueryParams& Params) const
	{
	}

	/** Called when the gun comes down again after a wall held it up. */
	virtual void NotifyGunRoomRestored()
	{
	}

	/** Adds the parts that are hidden together with the body when the camera is inside it. */
	virtual void GatherCameraHiddenParts(TArray<TWeakObjectPtr<UPrimitiveComponent>>& OutParts) const
	{
	}

	/** An InputID of INDEX_NONE binds no input. Does nothing for an empty class. */
	void GrantAbility(const TSubclassOf<UGameplayAbility>& Ability, const int32 InputID);

	/** Server only. Brings the character back with that share of the health, 0 to 1, but at least one point. */
	void ReviveWithHealth(const float HealthShare);

	/** For the constructors of the child classes, so that every machine knows the team from the start. */
	void SetTeam(const EEvacTeam InTeam)
	{
		Team = InTeam;
	}

	/** Client only. Sets the body to show until the server's pick arrives. Call it before the components are initialized. */
	void SetPlaceholderSurvivor(const UEvacSurvivorDefinition* Placeholder)
	{
		Survivor = Placeholder;
	}

private:
	/** Sets up the hidden body and the visible mesh. */
	void InitMeshes();

	void InitGameplayComponents();

	/** Makes the character the owner and the avatar of its ability system. Needed again after every controller change. */
	void InitAbilitySystem();

	UFUNCTION()
	void OnRep_Survivor();

	void TellSurvivorChanged() const;

	/** Applies the survivor: the visible mesh, the outfit, how it follows the body, and the locomotion layers. */
	void ApplySurvivor();

	/** Links the locomotion layers for the weapon in hand, or the unarmed ones. */
	void UpdateLocomotionLayers();

	/** Server only. Called when a hit lands. Replicates the reaction and tells the AI. */
	void OnDamaged(const FGameplayEffectSpec& Spec, const float Damage);

	/** Server only. Describes the hit for the reaction on every machine. The damage decides how hard it pushes. */
	void SetHitReaction(const FGameplayEffectContextHandle& Context, const FVector& From, const float Damage);

	/** Server only. Called when the health runs out. Empties the hands and lets the body go down. */
	void OnOutOfHealth(const FGameplayEffectSpec& Spec);

	UFUNCTION()
	void OnRep_Dead();

	UFUNCTION()
	void OnRep_HitReaction();

	/** Finds the point under the crosshair, see TryGetAimPoint. */
	void UpdateAimPoint();

	/** Checks whether the gun has room in front of it, see IsGunBlocked. */
	void UpdateGunRoom();

	/** Pushes the body with physics, or plays the montage for the side that the last hit came from. */
	void PlayHitReaction();

	UFUNCTION()
	void OnRep_PackedAcceleration();

	/** Links the locomotion layers for the new weapon in hand and ends what the hands were doing. */
	void OnActiveWeaponChanged();

	/** Which survivor this character is. The Blueprint default applies until the game mode assigns one. */
	UPROPERTY(EditDefaultsOnly, ReplicatedUsing = OnRep_Survivor, Category = "Evac|Survivor")
	TObjectPtr<const UEvacSurvivorDefinition> Survivor;

	/** The abilities of every character, apart from those below. Granted by the server on possession. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Abilities")
	TArray<TSubclassOf<UGameplayAbility>> DefaultAbilities;

	/** The melee combo of a tool. Shares the attack button with FireAbility: the weapon in hand decides which one starts. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Abilities")
	TSubclassOf<UGameplayAbility> AttackAbility;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Abilities")
	TSubclassOf<UGameplayAbility> FireAbility;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Abilities")
	TSubclassOf<UGameplayAbility> ReloadAbility;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;

	/** The body that players see. Follows the hidden body. */
	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<USkeletalMeshComponent> VisibleMesh;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacRagdollComponent> Ragdoll;

	/** The Blueprint sets its sounds. */
	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacFootstepComponent> Footsteps;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacHitPhysicsComponent> HitPhysics;

	/** How high above the center of the capsule the camera and the shots pass the body. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Shoulder", meta = (ForceUnits = "cm"))
	float ShoulderHeight = 65.f;

	/** ShoulderHeight while crouched, when the center of the capsule is lower. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Shoulder", meta = (ForceUnits = "cm"))
	float CrouchedShoulderHeight = 46.f;

	/** How far to the right of the center, across the view. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Shoulder", meta = (ClampMin = "0", ForceUnits = "cm"))
	float ShoulderAside = 55.f;

	/** How much farther out than the shoulder a lean goes, the same to both sides. */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Shoulder", meta = (ClampMin = "0", ForceUnits = "cm"))
	float LeanReach = 30.f;

	bool bHiddenFromCamera = false;
	TArray<TWeakObjectPtr<UPrimitiveComponent>> HiddenFromCamera;

	/** See TryGetAimPoint. */
	FVector AimPoint = FVector::ZeroVector;
	bool bHasAimPoint = false;

	/** See IsGunBlocked. */
	bool bGunBlocked = false;

	/**
	 * The saved network smoothing mode of another player's character. Smoothing is off while the body lies, because its location
	 * comes with the rest pose.
	 */
	TOptional<ENetworkSmoothingMode> SavedSmoothingMode;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacEquipmentComponent> Equipment;

	/** A default subobject, so that the ability system finds it. */
	UPROPERTY(Transient)
	TObjectPtr<UEvacHealthSet> HealthSet;

	UPROPERTY(Replicated)
	EEvacTeam Team = EEvacTeam::Survivors;

	/** See IsDead. */
	UPROPERTY(Transient, ReplicatedUsing = OnRep_Dead)
	bool bDead = false;

	UPROPERTY(Transient, ReplicatedUsing = OnRep_HitReaction)
	FEvacHitReaction HitReaction;

	/** The acceleration for other clients, whose animation needs it for starts and stops. */
	UPROPERTY(Transient, ReplicatedUsing = OnRep_PackedAcceleration)
	FEvacPackedAcceleration PackedAcceleration;

	/** The locomotion layers linked now, kept to unlink them when they change. */
	UPROPERTY(Transient)
	TSubclassOf<UAnimInstance> LinkedLocomotionLayers;

	/** Server only. Whether the abilities have been granted. A bot that takes over the body keeps them. */
	bool bAbilitiesGranted = false;
};
