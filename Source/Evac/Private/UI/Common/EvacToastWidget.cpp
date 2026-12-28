#include "UI/Common/EvacToastWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Evac.h"
#include "Loading/EvacLoadingScreen.h"
#include "UI/Common/EvacWidgetHelpers.h"

void UEvacToastWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetVisibility(ESlateVisibility::Collapsed);
}

void UEvacToastWidget::ShowMessage(const FText& Message, const EEvacMessageKind Kind)
{
	if (Message.IsEmpty())
	{
		ShowTime = -1.f;
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	UE::Evac::Widgets::SetText(MessageText, Message);
	Stripe->SetColorAndOpacity(Kind == EEvacMessageKind::Error ? ErrorColor : NewsColor);
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	ShowTime = 0.f;
	SetRenderOpacity(0.f);
	SetRenderTranslation(ComesFrom);
}

void UEvacToastWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (ShowTime < 0.f)
	{
		return;
	}
	const UEvacLoadingScreen* Loading = UEvacLoadingScreen::Get(this);
	if (IsValid(Loading) && Loading->IsShown())
	{
		// Behind the loading screen, the message could appear and disappear unseen.
		return;
	}
	// Fade-in and fade-out time of the message, s.
	constexpr float FadeSeconds = 0.2f;
	const bool bWasIn = ShowTime >= FadeSeconds;
	ShowTime += InDeltaTime;
	if (!bWasIn && ShowTime >= FadeSeconds)
	{
		UE_LOG(LogEvac, Log, TEXT("Menu: message shown: %s"), *MessageText->GetText().ToString());
	}
	const float In = FMath::Clamp(ShowTime / FadeSeconds, 0.f, 1.f);
	const float Out = StaySeconds > 0.f ? FMath::Clamp((ShowTime - StaySeconds) / FadeSeconds, 0.f, 1.f) : 0.f;
	const float Alpha = In * (1.f - Out);
	SetRenderOpacity(Alpha);
	SetRenderTranslation(ComesFrom * (1.0 - Alpha));
	if (Out >= 1.f)
	{
		SetVisibility(ESlateVisibility::Collapsed);
		ShowTime = -1.f;
	}
	else if (StaySeconds <= 0.f && In >= 1.f)
	{
		ShowTime = -1.f;
	}
}
