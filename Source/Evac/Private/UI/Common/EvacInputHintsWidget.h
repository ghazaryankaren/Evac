#pragma once

#include "CoreMinimal.h"
#include "CommonInputTypeEnum.h"
#include "CommonUserWidget.h"
#include "UI/Common/EvacHintButtonWidget.h"
#include "EvacInputHintsWidget.generated.h"

class UHorizontalBox;

/** What the mouse can do with a hint. */
enum class EEvacHintUse : uint8
{
	Reminder,
	/** Click it as a button: bind its OnClicked. */
	Button
};

/** The hint row. The screen fills it, and it redraws itself when the input device or the names of the gamepad's buttons change. */
UCLASS()
class UEvacInputHintsWidget : public UCommonUserWidget
{
	GENERATED_BODY()

public:
	void ClearHints();

	/** Returns null without a hint class. KeyName is needed only for EEvacHintKey::Other. */
	UEvacHintButtonWidget* AddHint(const EEvacHintKey Key, const FText& Text, const EEvacHintUse Use,
		const FText& KeyName = FText::GetEmpty());

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	bool IsGamepad() const;
	void OnInputTypeChanged(const ECommonInputType InputType);
	void OnSettingChanged();
	void ShowDevice(const bool bGamepad);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UHorizontalBox> HintsBox;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	TSubclassOf<UEvacHintButtonWidget> HintClass;

	UPROPERTY(EditDefaultsOnly, Category = "Evac|Look")
	float Gap = 36.f;
};
