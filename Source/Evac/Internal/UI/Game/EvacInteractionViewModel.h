#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "MVVMViewModelBase.h"
#include "UI/Common/EvacViewModelText.h"
#include "EvacInteractionViewModel.generated.h"

/**
 * Data for the interaction prompt. On foot the local player's interaction component writes it, in a vehicle UEvacPromptPresenter
 * does. The prompt widget only listens, so the prompt's look can change without gameplay code.
 */
UCLASS(BlueprintType)
class UEvacInteractionViewModel final : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void SetPromptVisible(const bool bInVisible)
	{
		UE_MVVM_SET_PROPERTY_VALUE(bPromptVisible, bInVisible);
	}
	bool IsPromptVisible() const
	{
		return bPromptVisible;
	}

	void SetScreenPosition(const FVector2D& InPosition)
	{
		UE_MVVM_SET_PROPERTY_VALUE(ScreenPosition, InPosition);
	}
	const FVector2D& GetScreenPosition() const
	{
		return ScreenPosition;
	}

	void SetHoldProgress(const float InProgress)
	{
		UE_MVVM_SET_PROPERTY_VALUE(HoldProgress, InProgress);
	}
	float GetHoldProgress() const
	{
		return HoldProgress;
	}

	void SetProgressVisible(const bool bInVisible)
	{
		UE_MVVM_SET_PROPERTY_VALUE(bProgressVisible, bInVisible);
	}
	bool IsProgressVisible() const
	{
		return bProgressVisible;
	}

	void SetKey(const FKey& InKey)
	{
		UE_MVVM_SET_PROPERTY_VALUE(Key, InKey);
	}
	const FKey& GetKey() const
	{
		return Key;
	}

	void SetKeyText(const FText& InText)
	{
		UE::Evac::ViewModel::SetText(this, KeyText, InText, ThisClass::FFieldNotificationClassDescriptor::KeyText);
	}
	const FText& GetKeyText() const
	{
		return KeyText;
	}

	/** What the key does ("Pick up", "Revive", "Get out"). If empty, only a refusal is shown and no key. */
	void SetActionText(const FText& InText)
	{
		UE::Evac::ViewModel::SetText(this, ActionText, InText, ThisClass::FFieldNotificationClassDescriptor::ActionText);
	}
	const FText& GetActionText() const
	{
		return ActionText;
	}

	void SetHold(const bool bInHold)
	{
		UE_MVVM_SET_PROPERTY_VALUE(bHold, bInHold);
	}
	bool IsHold() const
	{
		return bHold;
	}

	/** Why the action is blocked, or what to do first ("Stop to get out"). Empty if nothing is in the way. */
	void SetRefuseText(const FText& InText)
	{
		UE::Evac::ViewModel::SetText(this, RefuseText, InText, ThisClass::FFieldNotificationClassDescriptor::RefuseText);
	}
	const FText& GetRefuseText() const
	{
		return RefuseText;
	}

	/** Whether ScreenPosition is an object in the world. The prompt then puts a mark over it. */
	void SetPointVisible(const bool bInVisible)
	{
		UE_MVVM_SET_PROPERTY_VALUE(bPointVisible, bInVisible);
	}
	bool IsPointVisible() const
	{
		return bPointVisible;
	}

	void SetFuelVisible(const bool bInVisible)
	{
		UE_MVVM_SET_PROPERTY_VALUE(bFuelVisible, bInVisible);
	}
	bool IsFuelVisible() const
	{
		return bFuelVisible;
	}

	/** How full the vehicle's tank is, 0 to 1. Rises as the fuel flows, not with the hold. */
	void SetFuelShare(const float InShare)
	{
		UE_MVVM_SET_PROPERTY_VALUE(FuelShare, InShare);
	}
	float GetFuelShare() const
	{
		return FuelShare;
	}

	/** For test scripts. Returns the prompt as one text, such as "Hold E: Open", with any refusal or note on a line above. */
	UFUNCTION(BlueprintPure, Category = "Interaction")
	FText DescribePrompt() const
	{
		if (ActionText.IsEmpty())
		{
			return RefuseText;
		}
		const FText Line = FText::Format(bHold ? INVTEXT("Hold {0}: {1}") : INVTEXT("{0}: {1}"), KeyText, ActionText);
		return RefuseText.IsEmpty() ? Line : FText::Format(INVTEXT("{0}\n{1}"), RefuseText, Line);
	}

private:
	/** Whether there is a prompt to show. On foot that takes an object in focus that nobody else is using. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Interaction", meta = (AllowPrivateAccess = "true"))
	bool bPromptVisible = false;

	/** Position of the prompt's object, in viewport pixels. Valid only with bPointVisible. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Interaction", meta = (AllowPrivateAccess = "true"))
	FVector2D ScreenPosition = FVector2D::ZeroVector;

	/** 0 to 1. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Interaction", meta = (AllowPrivateAccess = "true"))
	float HoldProgress = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Interaction", meta = (AllowPrivateAccess = "true"))
	bool bProgressVisible = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Interaction|Designed", meta = (AllowPrivateAccess = "true"))
	FKey Key;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Interaction|Designed", meta = (AllowPrivateAccess = "true"))
	FText KeyText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Interaction|Designed", meta = (AllowPrivateAccess = "true"))
	FText ActionText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Interaction|Designed", meta = (AllowPrivateAccess = "true"))
	bool bHold = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Interaction|Designed", meta = (AllowPrivateAccess = "true"))
	FText RefuseText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Interaction|Designed", meta = (AllowPrivateAccess = "true"))
	bool bPointVisible = true;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Interaction|Designed", meta = (AllowPrivateAccess = "true"))
	bool bFuelVisible = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Interaction|Designed", meta = (AllowPrivateAccess = "true"))
	float FuelShare = 0.f;
};
