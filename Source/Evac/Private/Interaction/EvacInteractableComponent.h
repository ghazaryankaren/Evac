#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "EvacInteractableComponent.generated.h"

class AActor;
class AEvacSurvivorCharacter;
class UEvacInteractionDefinition;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInteractionDelegate, AEvacSurvivorCharacter*, Character);

/**
 * Makes any actor interactable. The prompt, the range and the visibility check use the location of this component. What an
 * interaction does is up to the owner, which binds to the events below and replicates its own result. The events fire on the
 * server.
 */
UCLASS(ClassGroup = (Evac), meta = (BlueprintSpawnableComponent))
class UEvacInteractableComponent final : public USceneComponent
{
	GENERATED_BODY()

public:
	UEvacInteractableComponent();

	const UEvacInteractionDefinition* GetDefinition() const
	{
		return Definition;
	}

	/** Not replicated, so call it on every machine. */
	void SetDefinition(const UEvacInteractionDefinition* NewDefinition)
	{
		Definition = NewDefinition;
	}

	/** Checked on every machine for the prompt and on the server for the use. Not set: everyone may use it. */
	void SetUseCondition(TFunction<bool(const AEvacSurvivorCharacter*)> Condition)
	{
		UseCondition = MoveTemp(Condition);
	}

	/** Text shown without a key when the use condition refuses the character. Not set or empty: no prompt at all. */
	void SetRefusalText(TFunction<FText(const AEvacSurvivorCharacter*)> Text)
	{
		RefusalText = MoveTemp(Text);
	}

	/** Replaces the definition's verb. Not set or empty: the verb is used. */
	void SetActionOverride(TFunction<FText(const AEvacSurvivorCharacter*)> Text)
	{
		ActionOverride = MoveTemp(Text);
	}

	/**
	 * For an object that the character walks along with during the hold. Both functions are called on both machines that run the
	 * hold. End is also called after a hold that the server refused.
	 *
	 * @param Begin Returns how far the character walks during the rest of the hold, world space.
	 */
	void SetHoldTravel(TFunction<FVector(AEvacSurvivorCharacter*)> Begin, TFunction<void(AEvacSurvivorCharacter*)> End)
	{
		HoldTravelBegin = MoveTemp(Begin);
		HoldTravelEnd = MoveTemp(End);
	}

	/**
	 * For a spot where the montage does not fit. Such a hold has no montage, lasts the full HoldDuration and uses
	 * PlainUseSpotDistance. Not set: always with the montage.
	 */
	void SetPlainHold(TFunction<bool(const AEvacSurvivorCharacter*)> Condition)
	{
		PlainHold = MoveTemp(Condition);
	}

	/**
	 * For an object that is used at one spot, such as a gate's switch, which can be far from the object's center: the HUD marker
	 * goes above this component, not above the object. Set it in the owner's constructor.
	 */
	void SetMarkedAtSpot(const bool bMarked)
	{
		bMarkedAtSpot = bMarked;
	}

	bool IsMarkedAtSpot() const
	{
		return bMarkedAtSpot;
	}

	/** Unset for a target that stands still. */
	TOptional<FVector> BeginHoldTravel(AEvacSurvivorCharacter* Character) const
	{
		return HoldTravelBegin ? HoldTravelBegin(Character) : TOptional<FVector>();
	}

	void EndHoldTravel(AEvacSurvivorCharacter* Character) const
	{
		if (HoldTravelEnd)
		{
			HoldTravelEnd(Character);
		}
	}

	bool ShouldPlayHoldMontage(const AEvacSurvivorCharacter* Character) const;

	/** 0 without a definition. */
	float GetHoldTimeFor(const AEvacSurvivorCharacter* Character) const;

	/** Server only. Share is 0 to 1. The next hold continues from there. */
	void SetHoldShareDone(const float Share);

	float GetHoldShareDone() const
	{
		return HoldShareDone;
	}

	/** Server only. False while the user is still on the way to the use spot. */
	bool IsHoldRunning() const;

	/** Server only. Called when the hold timer starts counting. */
	void NoteHoldRunning()
	{
		bHoldRunning = true;
	}

	FText GetActionTextFor(const AEvacSurvivorCharacter* Character) const;

	/** Returns the text shown instead of the prompt when UseCondition refuses the character, empty for none. */
	FText GetRefusalFor(const AEvacSurvivorCharacter* Character) const;

	void SetInteractionEnabled(const bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Interaction")
	bool IsInteractionEnabled() const
	{
		return bInteractionEnabled;
	}

	UFUNCTION(BlueprintPure, Category = "Interaction")
	AEvacSurvivorCharacter* GetCurrentUser() const
	{
		return CurrentUser;
	}

	/** Does not check range or visibility. */
	bool IsAvailableTo(const AEvacSurvivorCharacter* Character) const;

	/** Tolerance is added to the definition's range, to allow for latency on the server. */
	bool IsInRange(const AEvacSurvivorCharacter* Character, const float Tolerance = 0.f) const;

	/** ViewLocation is in world space. Neither the owner of this component nor pawns block the line. */
	bool IsVisibleFrom(const FVector& ViewLocation, const AActor* Viewer) const;

	/** The server's full check. */
	bool CanBeUsedBy(const AEvacSurvivorCharacter* Character) const;

	/** Returns 1 in front of the component, along its forward, and -1 behind. */
	int32 GetSideOf(const FVector& Location) const;

	/**
	 * OutLocation is the center of the capsule, world space, at the character's height, and on their side unless the target is
	 * one-sided. False when the definition has no use spot.
	 */
	bool TryGetUseSpot(const AEvacSurvivorCharacter* InCharacter, FVector& OutLocation, float& OutYaw) const;

	/**
	 * Returns the corners of the path around a one-sided target to its use spot, world space. Empty when the path is straight.
	 */
	TArray<FVector> GetWayRound(const AEvacSurvivorCharacter* Character) const;

	/**
	 * GetWayRound in the target's own plane: X along its forward, the target at the origin. Aside is how far from the center line
	 * to pass it, cm.
	 */
	static TArray<FVector2D> FindWayRound(const FVector2D& From, const float SpotDistance, const float Aside);

	/** For a character who got stuck on the way to the use spot. */
	bool CanBeUsedFromHere(const AEvacSurvivorCharacter* Character) const;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** All three are called by the interaction abilities, on the server only. */
	void BeginUse(AEvacSurvivorCharacter* Character);
	void CancelUse(AEvacSurvivorCharacter* Character);
	void CompleteUse(AEvacSurvivorCharacter* Character);

	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FOnInteractionDelegate OnInteractionStarted;

	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FOnInteractionDelegate OnInteractionCanceled;

	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FOnInteractionDelegate OnInteractionCompleted;

	/** Broadcast on every machine, see GetCurrentUser. */
	FSimpleMulticastDelegate OnUserChanged;

private:
	/** Lets the character pass through the other survivor. Only for a target with a use spot. */
	void LetPass(AEvacSurvivorCharacter* Character, const bool bPass) const;

	/** Server only. Null frees the target. */
	void SetCurrentUser(AEvacSurvivorCharacter* Character);

	/** Call it before changing any replicated field: a dormant owner would keep the change from the clients. */
	void WakeOwner() const;

	UFUNCTION()
	void OnRep_CurrentUser(AEvacSurvivorCharacter* Before);

	void TellUserChanged() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<const UEvacInteractionDefinition> Definition;

	/**
	 * Can only be used from the side that its forward faces. From elsewhere the character walks around it. For a target with a
	 * use spot.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction", meta = (AllowPrivateAccess = "true"))
	bool bOneSided = false;

	/** Distance from the target's center line when walking around it: half its width plus half a person's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction",
		meta = (ClampMin = "0", Units = "cm", EditCondition = "bOneSided", AllowPrivateAccess = "true"))
	float RoundBy = 90.f;

	TFunction<bool(const AEvacSurvivorCharacter*)> UseCondition;
	TFunction<FText(const AEvacSurvivorCharacter*)> RefusalText;
	TFunction<FText(const AEvacSurvivorCharacter*)> ActionOverride;
	TFunction<FVector(AEvacSurvivorCharacter*)> HoldTravelBegin;
	TFunction<void(AEvacSurvivorCharacter*)> HoldTravelEnd;
	TFunction<bool(const AEvacSurvivorCharacter*)> PlainHold;

	/**
	 * Added to the range on the server, because the client checked it a few frames earlier and the character may have moved
	 * since.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (ClampMin = "0", Units = "cm"))
	float ServerRangeTolerance = 50.f;

	UPROPERTY(Replicated)
	bool bInteractionEnabled = true;

	UPROPERTY(ReplicatedUsing = OnRep_CurrentUser)
	TObjectPtr<AEvacSurvivorCharacter> CurrentUser;

	UPROPERTY(Replicated)
	float HoldShareDone = 0.f;

	bool bHoldRunning = false;

	/** See SetMarkedAtSpot. */
	bool bMarkedAtSpot = false;
};
