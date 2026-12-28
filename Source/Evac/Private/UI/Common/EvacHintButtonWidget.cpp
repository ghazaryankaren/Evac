#include "UI/Common/EvacHintButtonWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "InputCoreTypes.h"
#include "UI/Common/EvacInputKeysSubsystem.h"
#include "UI/Common/EvacWidgetHelpers.h"

#define LOCTEXT_NAMESPACE "EvacMenu"

void UEvacHintButtonWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// The keys and the gamepad move only between the screen's own buttons.
	SetIsFocusable(false);
	CapLook.Brush = KeyPlate->GetBrush();
	CapLook.Color = KeyCapColor;
	CapLook.TextColor = KeyCapTextColor;
}

void UEvacHintButtonWidget::SetHint(const EEvacHintKey InKey, const FText& Text, const FText& InKeyName /*= FText::GetEmpty()*/)
{
	Key = InKey;
	KeyName = InKeyName;
	SetLabel(Text);
	UE::Evac::Widgets::ShowOrCollapse(SecondKey, Key == EEvacHintKey::LeftRight || Key == EEvacHintKey::UpDown);
}

void UEvacHintButtonWidget::ShowDevice(const bool bGamepad)
{
	FText First;
	FText Second;
	FKey PadKey;
	switch (Key)
	{
	case EEvacHintKey::Accept:
		First = LOCTEXT("KeyEnter", "Enter");
		PadKey = EKeys::Gamepad_FaceButton_Bottom;
		break;
	case EEvacHintKey::Back:
		First = LOCTEXT("KeyEsc", "Esc");
		PadKey = EKeys::Gamepad_FaceButton_Right;
		break;
	case EEvacHintKey::LeftRight:
		First = INVTEXT("\u2190");
		Second = INVTEXT("\u2192");
		break;
	case EEvacHintKey::UpDown:
		First = INVTEXT("\u2191");
		Second = INVTEXT("\u2193");
		break;
	case EEvacHintKey::Other:
		First = KeyName;
		SetRenderOpacity(bGamepad ? 0.f : 1.f);
		break;
	default:
		break;
	}
	// The arrows stay key caps on both devices.
	const bool bPadButton = bGamepad && PadKey.IsValid();
	const FText Name = bPadButton ? UEvacInputKeysSubsystem::GetKeyName(PadKey, UEvacInputKeysSubsystem::GetGamepadLabels()) : First;
	CapLook.Draw(KeyPlate, KeyText, bPadButton ? PadKey : FKey(), Name);
	UE::Evac::Widgets::SetText(SecondKeyText, Second);
}

#undef LOCTEXT_NAMESPACE
