#pragma once

#include "CoreMinimal.h"
#include "Characters/EvacCharacter.h"
#include "Characters/EvacSurvivorStats.h"
#include "EvacSurvivorCharacter.generated.h"

class AActor;
class AEvacGasCan;
class AEvacPushable;
class UAnimInstance;
class UAnimMontage;
class UCameraComponent;
class UEvacAIDefinition;
class UEvacAimComponent;
class UEvacBotDefinition;
class UEvacCameraRigComponent;
class UEvacDownedComponent;
class UEvacHealthRegenComponent;
class UEvacHeldGrenadeComponent;
class UEvacInputDefinition;
class UEvacInteractableComponent;
class UEvacInteractionComponent;
class UEvacInteractionDefinition;
class UEvacPeekComponent;
class UEvacPlayerControlsComponent;
class UEvacRiderComponent;
class UEvacThrowPreviewComponent;
class UEvacWeaponDefinition;
class UGameplayAbility;
class UInputComponent;
class UMotionWarpingComponent;
class UPrimitiveComponent;
class USpringArmComponent;

/**
 * One of the two survivors, controlled by a player or by the bot. Goes down at zero health and waits for the teammate to revive
 * them.
 *
 * The class puts the survivor together and passes the events of the engine and of the base class on to the components, which do
 * the work: aiming, riding in vehicles, getting up after a fall, interaction, the camera. It keeps only what several of them need
 * or what is too small for a component of its own, such as the carried gas can and the match stats.
 *
 * The ability system component lives on the character, not on the player state, so health and effects stay with the body when the
 * bot takes over. A downed survivor is revived rather than respawned.
 */
UCLASS(MinimalAPI)
class AEvacSurvivorCharacter : public AEvacCharacter
{
	GENERATED_BODY()

public:
	explicit AEvacSurvivorCharacter(const FObjectInitializer& ObjectInitializer);

	/** Returns every survivor in the world, whether a player or the bot controls them. */
	static TArray<AEvacSurvivorCharacter*> FindAll(const UObject* WorldContext);

	/**
	 * Server only. Whether a player controls this survivor. True at the wheel too, where the player's controller possesses the
	 * vehicle and the character has no controller.
	 */
	bool HasPlayer() const;

	virtual void PostInitializeComponents() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void UnPossessed() override;
	virtual void NotifyControllerChanged() override;
	virtual void Restart() override;
	virtual void OnRep_AttachmentReplication() override;
	virtual bool CanCrouch() const override;
	virtual void OnStartCrouch(const float HalfHeightAdjust, const float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(const float HalfHeightAdjust, const float ScaledHalfHeightAdjust) override;

	/**
	 * The server puts a survivor who falls below KillZ back at the last checkpoint. Destroying them would end the game for their
	 * player.
	 */
	virtual void FellOutOfWorld(const UDamageType& DamageType) override;

	virtual const UEvacAIDefinition* GetAIDefinition() const override;
	virtual bool IsAimingDownSights() const override;
	virtual int32 GetLean() const override;
	virtual float GetShotSpread() const override;
	virtual bool IsHeadDown() const override;
	virtual bool IsGettingUp() const override;
	virtual AActor* GetCurrentVehicle() const override;
	virtual bool HasFreeHands() const override;

	UEvacPlayerControlsComponent* GetControls() const
	{
		return Controls;
	}
	UEvacAimComponent* GetAim() const
	{
		return Aim;
	}
	UEvacThrowPreviewComponent* GetThrowPreview() const
	{
		return ThrowPreview;
	}
	UEvacInteractionComponent* GetInteraction() const
	{
		return Interaction;
	}
	UMotionWarpingComponent* GetMotionWarping() const
	{
		return MotionWarping;
	}
	UEvacRiderComponent* GetRider() const
	{
		return Rider;
	}

	/** Returns the spot where a teammate revives this survivor. Enabled only while they are down. */
	UEvacInteractableComponent* GetReviveSpot() const
	{
		return ReviveSpot;
	}

	/** Never null. A survivor with no definition assigned gets one with no actions set. */
	const UEvacInputDefinition* GetInputDefinition() const;

	void SetCrouched(const bool bDown);

	/** Disables movement while the character sits in a vehicle, lies on the ground or gets up. Call it when any of these changes. */
	void UpdateMovementMode();

	/** Eases this machine's camera to the weapon's aiming view, or back to the normal one for null. */
	void SetAimView(const UEvacWeaponDefinition* AimedWeapon);

	/**
	 * Whether leaning to that side, -1 left or 1 right, would see past the cover that blocks the view now. Local player only. The
	 * HUD uses it to show the lean key; leaning itself is always allowed.
	 */
	UFUNCTION(BlueprintPure, Category = "Evac|Movement")
	bool IsPeekUseful(int32 Side) const;

	/**
	 * Returns the heavy object that the character is pushing, null for none. Known on every machine. While pushing, the legs walk
	 * without any move input and the hands rest on the object.
	 */
	const AEvacPushable* GetPushed() const;

	/** Called by the pushed object: with itself when the push starts, with null when it ends. */
	void SetPushed(const AEvacPushable* Thing);

	/** Returns the world time when this machine last started a dodge, s. Used for the cooldown. */
	float GetLastDodgeTime() const
	{
		return LastDodgeTime;
	}

	void SetLastDodgeTime(const float Time)
	{
		LastDodgeTime = Time;
	}

	/** Returns the world time when this machine last started a throw, s. Used for the cooldown. */
	float GetLastGrenadeTime() const
	{
		return LastGrenadeTime;
	}

	void SetLastGrenadeTime(const float Time);

	/**
	 * Puts a downed survivor back on their feet. Does nothing for one who is not down.
	 *
	 * @param HealthShare Share of the maximum health to start with, 0 to 1. At least one point.
	 * @param bGetUp The survivor gets up from the ground, as after a teammate's help, instead of standing at once.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Evac|Combat")
	void Revive(float HealthShare = 1.f, bool bGetUp = false);

	/** Server only. Draws the weapon that a fall or a ride took out of the hand. The bot draws its own. */
	void TakeUpWeapon();

	AEvacGasCan* GetCarriedGasCan() const
	{
		return CarriedGasCan;
	}

	/** Server only. Called by the can when it is picked up, and with null when it has left the hand for good. */
	void SetCarriedGasCan(AEvacGasCan* GasCan);

	/** Returns the multiplier for every movement speed, below 1 with a gas can in hand. The owner and the server agree on it. */
	float GetCarrySpeedMultiplier() const;

	/** Whether the bot plays this survivor. Known on every machine. */
	bool IsBot() const
	{
		return bBot;
	}

	/** Returns the bot's data, null for a player. */
	const UEvacBotDefinition* GetBotDefinition() const
	{
		return BotDefinition;
	}

	/**
	 * Server only. Turns the character into the bot, or back into a player's survivor for null. Call it before the spawn finishes
	 * or before an AI controller takes over; in the second case, follow it with ApplyBotDefinition.
	 */
	void SetBotDefinition(const UEvacBotDefinition* Definition);

	/** Server only. Arms the bot with its weapon. Needs the controller, because equipping goes through it. */
	void ApplyBotDefinition();

	const FEvacSurvivorStats& GetStats() const
	{
		return Stats;
	}

	/** Server only. */
	void AddKill()
	{
		++Stats.Kills;
	}

	/** Server only. Counts a teammate revived. */
	void AddLift()
	{
		++Stats.Lifts;
	}

	/** Server only. Counts one shot, and whether it hit an enemy. */
	void RecordShot(const bool bHit);

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	/** Broadcast on every machine, see GetCarriedGasCan. */
	FSimpleMulticastDelegate OnCarriedGasCanChanged;

	/** Broadcast when this machine starts a throw, see GetLastGrenadeTime. */
	FSimpleMulticastDelegate OnGrenadeThrown;

protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void GrantAbilities() override;
	virtual void ApplyRoleDefinition() override;
	virtual void InitHealth() override;
	virtual void NotifyHurt(const FVector& From) override;
	virtual void NotifyGoingDown() override;
	virtual void NotifyDied(AActor* Killer) override;
	virtual bool ShouldLayDownOnDeath() const override
	{
		return true;
	}
	virtual void ApplyDeadState() override;
	virtual void GoDown(UAnimInstance* BodyAnimation, UAnimMontage* DeathMontage) override;
	virtual void ComeBack(UAnimInstance* BodyAnimation, UAnimMontage* DeathMontage) override;
	virtual bool CanPlayHitMontage() const override;
	virtual void AddGunRoomIgnoredActors(FCollisionQueryParams& Params) const override;
	virtual void NotifyGunRoomRestored() override;
	virtual void GatherCameraHiddenParts(TArray<TWeakObjectPtr<UPrimitiveComponent>>& OutParts) const override;

private:
	void InitCamera();

	UFUNCTION()
	void OnRep_CarriedGasCan();

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Abilities")
	TSubclassOf<UGameplayAbility> AimAbility;

	/**
	 * Started by a gameplay event that carries the direction. Not in DefaultAbilities, because a Blueprint keeps its own copy of
	 * that list and would miss an entry added in C++.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Evac|Abilities")
	TSubclassOf<UGameplayAbility> DodgeAbility;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Abilities")
	TSubclassOf<UGameplayAbility> GrenadeAbility;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Input")
	TObjectPtr<const UEvacInputDefinition> InputDefinition;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Combat")
	TObjectPtr<const UEvacInteractionDefinition> ReviveInteraction;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacPlayerControlsComponent> Controls;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacCameraRigComponent> CameraRig;

	/** Local player only. Finds the sides worth leaning to. */
	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacPeekComponent> Peek;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacAimComponent> Aim;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacHeldGrenadeComponent> HeldGrenade;

	/** Local player only. Shows the grenade's arc while the throw button is held. */
	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacThrowPreviewComponent> ThrowPreview;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacHealthRegenComponent> HealthRegen;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacInteractionComponent> Interaction;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UMotionWarpingComponent> MotionWarping;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacRiderComponent> Rider;

	UPROPERTY(VisibleAnywhere, Category = "Evac|Components")
	TObjectPtr<UEvacDownedComponent> Downed;

	/** Where a teammate holds the interact button to revive this survivor. Enabled only while they are down. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UEvacInteractableComponent> ReviveSpot;

	/** World time when this machine last started a dodge, s. */
	float LastDodgeTime = -1000.f;

	/** World time when this machine last started a throw, s. */
	float LastGrenadeTime = -1000.f;

	/** See GetPushed. */
	TWeakObjectPtr<const AEvacPushable> Pushed;

	/** Server only. The bot's data while it plays this survivor. */
	UPROPERTY(Transient)
	TObjectPtr<const UEvacBotDefinition> BotDefinition;

	UPROPERTY(Transient, Replicated)
	FEvacSurvivorStats Stats;

	UPROPERTY(Transient, Replicated)
	bool bBot = false;

	/** Replicated so that the owner moves at the same reduced speed as on the server. */
	UPROPERTY(Transient, ReplicatedUsing = OnRep_CarriedGasCan)
	TObjectPtr<AEvacGasCan> CarriedGasCan;
};
