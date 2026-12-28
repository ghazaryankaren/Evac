#include "UI/Game/EvacVitalsWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/Common/EvacFieldBinding.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Game/EvacVitalsViewModel.h"

namespace EvacVitalsWidget
{
	/** A low health pulse is two opacity dips close together. Length of a pulse, s, and depth of the dips. */
	constexpr float BeatSeconds = 1.1f;
	constexpr float BeatDepth = 0.39f;

	/** One dip: its center and half its length, as fractions of the pulse. */
	struct FDip
	{
		float Middle = 0.f;
		float Half = 1.f;
	};
	constexpr FDip FirstDip{ 0.15f, 0.12f };
	constexpr FDip SecondDip{ 0.32f, 0.08f };

	/** Returns the depth of this dip at this fraction of the pulse: 1 at its center, 0 outside it. */
	float GetDepth(const FDip& Dip, const float Beat)
	{
		return FMath::Max(0.f, 1.f - FMath::Abs(Beat - Dip.Middle) / Dip.Half);
	}
}

void UEvacVitalsWidget::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

void UEvacVitalsWidget::SetViewModel(UEvacVitalsViewModel* InViewModel, const int32 InLowHealth)
{
	if (ViewModel == InViewModel)
	{
		return;
	}
	Unbind();
	ViewModel = InViewModel;
	LowHealth = InLowHealth;
	using FFields = UEvacVitalsViewModel::FFieldNotificationClassDescriptor;
	UE::Evac::Fields::Bind<UEvacVitalsWidget>(ViewModel, this,
		{
			{ FFields::SurvivorName, &UEvacVitalsWidget::RefreshSurvivor },
			{ FFields::Portrait, &UEvacVitalsWidget::RefreshSurvivor },
			{ FFields::HealthValue, &UEvacVitalsWidget::RefreshHealth },
			{ FFields::HealthShare, &UEvacVitalsWidget::RefreshHealth },
		});
	Refresh();
}

void UEvacVitalsWidget::Unbind()
{
	if (IsValid(ViewModel))
	{
		ViewModel->RemoveAllFieldValueChangedDelegates(this);
	}
	ViewModel = nullptr;
}

void UEvacVitalsWidget::Refresh()
{
	if (IsValid(ViewModel))
	{
		RefreshSurvivor();
		RefreshHealth();
	}
}

void UEvacVitalsWidget::RefreshSurvivor()
{
	UE::Evac::Widgets::SetText(NameText, ViewModel->GetSurvivorName());
	UTexture2D* Face = ViewModel->GetPortrait();
	if (IsValid(Face) && Portrait->GetBrush().GetResourceObject() != Face)
	{
		Portrait->SetBrushResourceObject(Face);
	}
}

void UEvacVitalsWidget::RefreshHealth()
{
	const int32 Health = ViewModel->GetHealthValue();
	const bool bLow = Health <= LowHealth;
	const FLinearColor Color = bLow ? LowColor : AliveColor;
	ValueText->SetText(Health > 0 ? FText::AsNumber(Health) : DownText);
	ValueText->SetColorAndOpacity(FSlateColor(Color));
	PortraitLine->SetColorAndOpacity(Color);
	PortraitFrame->SetColorAndOpacity(bLow ? LowColor : FrameColor);
	if (IsValid(PulseIcon))
	{
		UE::Evac::Widgets::ShowOrCollapse(PulseIcon, Health > 0);
		PulseIcon->SetColorAndOpacity(Color);
	}
	Bar->SetColorAndOpacity(Color);
	if (bLow != bShownLow)
	{
		bShownLow = bLow;
		BeatStart = FPlatformTime::Seconds();
	}
	WantedShare = FMath::Clamp(ViewModel->GetHealthShare(), 0.f, 1.f);
}

void UEvacVitalsWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (ShownShare != WantedShare)
	{
		// At this speed the bar takes about 0.65 s. A difference this small ends the run.
		constexpr float RunSpeed = 7.f;
		constexpr float CloseEnough = 0.002f;
		ShownShare = FMath::FInterpTo(FMath::Max(ShownShare, 0.f), WantedShare, InDeltaTime, RunSpeed);
		ShownShare = FMath::IsNearlyEqual(ShownShare, WantedShare, CloseEnough) ? WantedShare : ShownShare;
		if (UMaterialInstanceDynamic* Look = Bar->GetDynamicMaterial())
		{
			Look->SetScalarParameterValue(TEXT("Percent"), ShownShare);
		}
	}
	float Opacity = 1.f;
	if (bShownLow)
	{
		using namespace EvacVitalsWidget;
		const float Beat = FMath::Fmod(static_cast<float>(FPlatformTime::Seconds() - BeatStart), BeatSeconds) / BeatSeconds;
		Opacity = 1.f - BeatDepth * FMath::Max(GetDepth(FirstDip, Beat), GetDepth(SecondDip, Beat));
	}
	for (UWidget* Part : { static_cast<UWidget*>(Bar.Get()), static_cast<UWidget*>(PulseIcon.Get()) })
	{
		if (IsValid(Part) && Part->GetRenderOpacity() != Opacity)
		{
			Part->SetRenderOpacity(Opacity);
		}
	}
}
