#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "EvacPushable.generated.h"

class AEvacSurvivorCharacter;
class AEvacVehicle;
class UAnimMontage;
class UAudioComponent;
class UEvacInteractableComponent;
class USceneComponent;
class USoundBase;
class UStaticMeshComponent;

/** How the pusher's hands and body rest against the object, world space. */
struct FEvacPushHands
{
	/** Wrist locations. */
	FVector Right = FVector::ZeroVector;
	FVector Left = FVector::ZeroVector;

	/** The directions in which the fingers point and the palms press. */
	FVector Fingers = FVector::ForwardVector;
	FVector Palm = FVector::DownVector;

	/** The body's lean into the push, degrees. */
	float Lean = 0.f;
};

/** Replicated state of a pushable that a vehicle ran into. */
USTRUCT()
struct FEvacPushableKnock
{
	GENERATED_BODY()

	UPROPERTY()
	bool bKnocked = false;

	UPROPERTY()
	FVector_NetQuantize Velocity = FVector::ZeroVector;

	/** Set once the object has come to rest on the server, with its place there. Only for players who did not see it fly. */
	UPROPERTY()
	bool bRests = false;

	UPROPERTY()
	FVector_NetQuantize10 RestLocation = FVector::ZeroVector;

	UPROPERTY()
	FRotator RestRotation = FRotator::ZeroRotator;
};

/**
 * A heavy object on wheels that a player leans into and rolls out of the way, along a straight line, for as long as the button is
 * held. It stays where it was left, and the next hold continues from there. One player pushes at a time; the bot does not push. A
 * fast enough vehicle knocks the object aside, and from then on it is cosmetic debris that settles on each machine on its own.
 *
 * The server moves the object while the hold runs and sends how far it is; the clients follow. The player's walk behind it is a
 * root motion source of the interact ability, predicted like the rest of their movement.
 */
UCLASS()
class AEvacPushable : public AActor
{
	GENERATED_BODY()

public:
	AEvacPushable();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(const float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Returns how far the object has rolled: 0 where it was placed, 1 at the end of its path. */
	UFUNCTION(BlueprintPure, Category = "Evac|Pushable")
	float GetShare() const
	{
		return Share;
	}

	/** Whether the object stands over that point on the floor, so that an item there cannot be taken. Works on any machine. */
	bool IsCovering(const FVector& Point) const;

	/** Finds how the pusher's hands rest on the object. Returns false unless InPlaying is the push montage. */
	bool TryGetHands(const UAnimMontage* InPlaying, FEvacPushHands& OutHands) const;

private:
	/** Returns the vehicle right in front of the object that is fast enough to knock it aside, null if there is none. */
	const AEvacVehicle* FindRammingVehicle() const;

	/** Server only. Knocks the object aside if a vehicle rams it. */
	void LookForVehicle();

	/**
	 * Clients only. The object does not stop the player's own vehicle that is about to knock it aside. Their vehicle trails the
	 * server's by about as much as the news of the knock, so at full speed it would bounce off the object first.
	 */
	void LetOwnVehicleThrough();

	UFUNCTION()
	void OnRep_Knock();

	/**
	 * Throws the object off its path on this machine and puts it to rest a few seconds later. If it already rests on the server,
	 * lays it down there at once. Only the first call has an effect.
	 */
	void ApplyKnock();

	void ComeToRest();

	/** Lets the pusher and the object pass through each other, because the pusher walks into the space the object leaves. */
	void LetThrough(AEvacSurvivorCharacter* Character, const bool bThrough);

	/** Returns the full path the object rolls, world space. */
	FVector GetWay() const;

	/**
	 * Returns the share of the path at which the object stands right in front of a pushing client's body, on their own machine
	 * and on the server. Below 0 on other machines and when no client is pushing.
	 */
	float GetShareBeforeClient() const;

	/** Moves the body to that share of the path. */
	void PlaceAt(const float At);

	/** Server only. Rolls the object on while the hold runs. */
	void AdvancePush(const float DeltaSeconds);

	/**
	 * Server only. Whether the object can roll this far ahead. A character that the server moves is shoved along, while a player
	 * or a vehicle in the way stops the object.
	 */
	bool HasRoomFor(const FVector& RollStep) const;

	/** Moves the shown position toward Share on this machine. Returns whether the body moved. */
	bool UpdateShownShare(const float DeltaSeconds);

	void UpdateRollSound(const bool bRolls);

	UFUNCTION()
	void OnPushStarted(AEvacSurvivorCharacter* Character);

	UFUNCTION()
	void OnPushStopped(AEvacSurvivorCharacter* Character);

	UFUNCTION()
	void OnPushDone(AEvacSurvivorCharacter* Character);

	UFUNCTION()
	void OnRep_Pusher(AEvacSurvivorCharacter* Before);

	/** Where the object was placed: the start of its path. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Pushable", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> Start;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Pushable", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> Body;

	/** On the side the object is pushed from, its forward toward the pusher. Its definition must be a hold with a use spot. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Evac|Pushable", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UEvacInteractableComponent> Interactable;

	/** How far the object rolls, against the interactable's forward. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Pushable", meta = (AllowPrivateAccess = "true", ClampMin = "50", Units = "cm"))
	float Distance = 400.f;

	/**
	 * The left wrist relative to the interactable, cm: toward the pusher, to its right, up. The right wrist mirrors it. The
	 * default suits the dumpster: behind the rim at its end, 113 cm above the floor.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Pushable", meta = (AllowPrivateAccess = "true"))
	FVector HandsAt = FVector(5.f, 27.f, -4.f);

	/** How far up the fingers point over the rim. The palm presses forward and down on it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Pushable", meta = (AllowPrivateAccess = "true", ClampMin = "0", ClampMax = "90", Units = "deg"))
	float FingersUp = 35.f;

	/** How far the pusher leans into the object from the lower back. */
	UPROPERTY(EditAnywhere, Category = "Evac|Pushable", meta = (AllowPrivateAccess = "true", ClampMin = "0", ClampMax = "45", Units = "deg"))
	float PusherLean = 14.f;

	/** Plays while the object rolls. Must loop. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Evac|Pushable", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USoundBase> RollSound;

	/** Sent to the objectives when the way is clear. Empty: nothing is sent. */
	UPROPERTY(EditAnywhere, Category = "Evac|Pushable", meta = (Categories = "Objective"))
	FGameplayTag ClearedEvent;

	/**
	 * If the object is released at this share of its path or farther, the way counts as clear, because the pickup already fits
	 * through.
	 */
	UPROPERTY(EditAnywhere, Category = "Evac|Pushable", meta = (ClampMin = "0", ClampMax = "1"))
	float ClearedShare = 1.f;

	/** A vehicle faster than this knocks the object aside; a slower one stops against it. */
	UPROPERTY(EditAnywhere, Category = "Evac|Pushable", meta = (ClampMin = "1", Units = "km/h"))
	float KnockSpeed = 8.f;

	/** The object's mass once it is knocked aside. */
	UPROPERTY(EditAnywhere, Category = "Evac|Pushable", meta = (ClampMin = "1", Units = "kg"))
	float KnockedMass = 120.f;

	UPROPERTY(Transient, ReplicatedUsing = OnRep_Knock)
	FEvacPushableKnock Knock;

	bool bKnockApplied = false;

	/** How far the object is on the server, 0 to 1. */
	UPROPERTY(Transient, Replicated)
	float Share = 0.f;

	UPROPERTY(Transient, ReplicatedUsing = OnRep_Pusher)
	TObjectPtr<AEvacSurvivorCharacter> Pusher;

	/** Shown on this machine: follows a pushing client (GetShareBeforeClient), otherwise eases to Share. */
	float ShownShare = 0.f;

	/** Until this world time, s, a Share that lags behind the client's push does not pull the object back. */
	double ClientPushUntil = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> RollAudio;

	/** Puts the object to rest after it was knocked aside. */
	FTimerHandle RestTimerHandle;
};
