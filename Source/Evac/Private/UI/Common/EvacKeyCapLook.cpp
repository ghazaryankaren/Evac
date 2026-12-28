#include "UI/Common/EvacKeyCapLook.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "InputCoreTypes.h"
#include "Settings/EvacUserSettings.h"
#include "UI/Common/EvacInputKeysSubsystem.h"
#include "UI/Common/EvacWidgetHelpers.h"

namespace EvacKeyCapLook
{
	struct FFaceButton
	{
		FKey Key;
		FLinearColor XboxColor;
		FLinearColor PlayStationColor;
	};

	/** Returns null if the key is not a gamepad face button. */
	const FFaceButton* FindFaceButton(const FKey& Key)
	{
		static const FFaceButton Buttons[] = {
			{ EKeys::Gamepad_FaceButton_Bottom, FLinearColor(0.0497f, 0.332f, 0.0423f, 1.f), FLinearColor(0.0595f, 0.156f, 0.552f, 1.f) },
			{ EKeys::Gamepad_FaceButton_Right, FLinearColor(0.578f, 0.0395f, 0.0252f, 1.f), FLinearColor(0.578f, 0.0395f, 0.0252f, 1.f) },
			{ EKeys::Gamepad_FaceButton_Left, FLinearColor(0.0284f, 0.147f, 0.651f, 1.f), FLinearColor(0.515f, 0.0908f, 0.305f, 1.f) },
			{ EKeys::Gamepad_FaceButton_Top, FLinearColor(0.658f, 0.376f, 0.0070f, 1.f), FLinearColor(0.0212f, 0.262f, 0.156f, 1.f) },
		};
		for (const FFaceButton& Button : Buttons)
		{
			if (Button.Key == Key)
			{
				return &Button;
			}
		}
		return nullptr;
	}
}

bool FEvacKeyCapLook::IsFaceButton(const FKey& Key)
{
	return EvacKeyCapLook::FindFaceButton(Key) != nullptr;
}

void FEvacKeyCapLook::Draw(UImage* Plate, UTextBlock* Text, const FKey& Key, const FText& KeyName) const
{
	if (!IsValid(Plate) || !IsValid(Text))
	{
		return;
	}
	Text->SetText(KeyName);
	if (const EvacKeyCapLook::FFaceButton* Button = EvacKeyCapLook::FindFaceButton(Key))
	{
		const bool bPlayStation = UEvacInputKeysSubsystem::GetGamepadLabels() == EEvacGamepadLabels::PlayStation;
		Plate->SetBrush(UE::Evac::Widgets::MakeRoundBrush(Brush.ImageSize));
		Plate->SetColorAndOpacity(bPlayStation ? Button->PlayStationColor : Button->XboxColor);
		Text->SetColorAndOpacity(FSlateColor(FLinearColor::White));
	}
	else
	{
		Plate->SetBrush(Brush);
		Plate->SetColorAndOpacity(Color);
		Text->SetColorAndOpacity(TextColor);
	}
}
