#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "UI/Common/EvacViewModelText.h"
#include "EvacVitalsViewModel.generated.h"

class AEvacSurvivorCharacter;
class UTexture2D;
struct FOnAttributeChangeData;

/**
 * One survivor's portrait, name and health for the HUD. Updates on that survivor's events. The setters are public only for
 * UEvacHUDStandIn, whose models follow nobody.
 */
UCLASS(BlueprintType)
class UEvacVitalsViewModel final : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	/**
	 * Starts showing this survivor. Calling it again with the same one does nothing, so any event may call it. Null keeps the
	 * last values, and only IsPresent turns false.
	 */
	void Follow(AEvacSurvivorCharacter* NewSurvivor);

	void SetPresent(const bool bInPresent)
	{
		UE_MVVM_SET_PROPERTY_VALUE(bPresent, bInPresent);
	}
	bool IsPresent() const
	{
		return bPresent;
	}

	void SetSurvivorName(const FText& InText)
	{
		UE::Evac::ViewModel::SetText(this, SurvivorName, InText, ThisClass::FFieldNotificationClassDescriptor::SurvivorName);
	}
	const FText& GetSurvivorName() const
	{
		return SurvivorName;
	}

	void SetPortrait(UTexture2D* InPortrait)
	{
		UE_MVVM_SET_PROPERTY_VALUE(Portrait, InPortrait);
	}
	UTexture2D* GetPortrait() const
	{
		return Portrait;
	}

	void SetHealthValue(const int32 InValue)
	{
		UE_MVVM_SET_PROPERTY_VALUE(HealthValue, InValue);
	}
	int32 GetHealthValue() const
	{
		return HealthValue;
	}

	void SetHealthShare(const float InShare)
	{
		UE_MVVM_SET_PROPERTY_VALUE(HealthShare, InShare);
	}
	float GetHealthShare() const
	{
		return HealthShare;
	}

	void SetDown(const bool bInDown)
	{
		UE_MVVM_SET_PROPERTY_VALUE(bDown, bInDown);
	}
	bool IsDown() const
	{
		return bDown;
	}

	void SetBeingLifted(const bool bInBeingLifted)
	{
		UE_MVVM_SET_PROPERTY_VALUE(bBeingLifted, bInBeingLifted);
	}
	bool IsBeingLifted() const
	{
		return bBeingLifted;
	}

private:
	void Unfollow();

	/** Reads everything from the survivor. */
	void Refresh();

	void OnVitalsChanged();
	void OnHealthChanged(const FOnAttributeChangeData& Data);

	TWeakObjectPtr<AEvacSurvivorCharacter> Survivor;

	/** The survivor exists, and who they are is known. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Vitals", meta = (AllowPrivateAccess = "true"))
	bool bPresent = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Vitals", meta = (AllowPrivateAccess = "true"))
	FText SurvivorName;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Vitals", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UTexture2D> Portrait;

	/** 0 while they are down. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Vitals", meta = (AllowPrivateAccess = "true"))
	int32 HealthValue = 100;

	/** 0 to 1. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Vitals", meta = (AllowPrivateAccess = "true"))
	float HealthShare = 1.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Vitals", meta = (AllowPrivateAccess = "true"))
	bool bDown = false;

	/** The teammate is reviving this survivor. Stays false while they are on their feet. */
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "HUD|Vitals", meta = (AllowPrivateAccess = "true"))
	bool bBeingLifted = false;
};
