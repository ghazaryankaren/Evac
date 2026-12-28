#include "UI/Game/EvacDownOverlayWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/Common/EvacFieldBinding.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Game/EvacVitalsViewModel.h"

void UEvacDownOverlayWidget::SetViewModel(UEvacVitalsViewModel* InViewModel, const int32 InLowHealth)
{
	LowHealth = InLowHealth;
	if (ViewModel == InViewModel)
	{
		return;
	}
	Unbind();
	ViewModel = InViewModel;
	using FFields = UEvacVitalsViewModel::FFieldNotificationClassDescriptor;
	UE::Evac::Fields::Bind<UEvacDownOverlayWidget>(ViewModel, this,
		{
			{ FFields::bDown, &UEvacDownOverlayWidget::Refresh },
			{ FFields::bBeingLifted, &UEvacDownOverlayWidget::Refresh },
		});
	Refresh();
}

void UEvacDownOverlayWidget::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

void UEvacDownOverlayWidget::Unbind()
{
	if (IsValid(ViewModel))
	{
		ViewModel->RemoveAllFieldValueChangedDelegates(this);
	}
	ViewModel = nullptr;
}

void UEvacDownOverlayWidget::Refresh()
{
	if (!IsValid(ViewModel))
	{
		return;
	}
	using namespace UE::Evac::Widgets;
	const bool bDown = ViewModel->IsDown();
	ShowOrCollapse(DownBox, bDown);
	ShowOrCollapse(DownVignette, bDown);
	SetText(DownHintText, ViewModel->IsBeingLifted() ? BeingLiftedHint : DownHint);
	if (!bDown)
	{
		DownTime = -1.f;
	}
	else if (DownTime < 0.f)
	{
		DownTime = 0.f;
		if (IsValid(DownVignette))
		{
			DownVignette->SetRenderOpacity(0.f);
		}
	}
}

void UEvacDownOverlayWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	AdvanceHurt(InDeltaTime);
	AdvanceFall(InDeltaTime);
}

void UEvacDownOverlayWidget::AdvanceHurt(const float DeltaTime)
{
	if (!IsValid(HurtVignette) || !IsValid(ViewModel))
	{
		return;
	}
	// How fast the red comes and goes, as a fraction per second.
	constexpr float HurtSpeed = 2.5f;
	// A downed player already has red over the whole screen.
	const bool bHurt = ViewModel->GetHealthValue() > 0 && ViewModel->GetHealthValue() <= LowHealth;
	HurtShare = FMath::FInterpConstantTo(HurtShare, bHurt ? 1.f : 0.f, DeltaTime, HurtSpeed);
	UE::Evac::Widgets::ShowOrCollapse(HurtVignette, HurtShare > 0.f);
	if (UMaterialInstanceDynamic* Red = HurtShare > 0.f ? HurtVignette->GetDynamicMaterial() : nullptr)
	{
		Red->SetScalarParameterValue(TEXT("Amount"), HurtShare);
	}
}

void UEvacDownOverlayWidget::AdvanceFall(const float DeltaTime)
{
	constexpr float FadeSeconds = 0.4f;
	if (IsValid(DownVignette) && DownTime >= 0.f && DownTime < FadeSeconds)
	{
		DownTime += DeltaTime;
		DownVignette->SetRenderOpacity(FMath::Clamp(DownTime / FadeSeconds, 0.f, 1.f));
	}
}
