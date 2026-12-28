#include "UI/Game/EvacObjectiveWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "UI/Common/EvacFieldBinding.h"
#include "UI/Common/EvacWidgetHelpers.h"
#include "UI/Game/EvacObjectiveViewModel.h"

void UEvacObjectiveWidget::SetViewModel(UEvacObjectiveViewModel* InViewModel)
{
	if (ViewModel == InViewModel)
	{
		return;
	}
	Unbind();
	ViewModel = InViewModel;
	using FFields = UEvacObjectiveViewModel::FFieldNotificationClassDescriptor;
	UE::Evac::Fields::Bind<UEvacObjectiveWidget>(ViewModel, this,
		{
			{ FFields::MissionText, &UEvacObjectiveWidget::RefreshMission },
			{ FFields::bHoldTimerVisible, &UEvacObjectiveWidget::RefreshMission },
			{ FFields::HoldSeconds, &UEvacObjectiveWidget::RefreshTimer },
			{ FFields::ObjectiveNumber, &UEvacObjectiveWidget::RefreshCount },
			{ FFields::ObjectiveTotal, &UEvacObjectiveWidget::RefreshCount },
			{ FFields::ObjectiveIcon, &UEvacObjectiveWidget::RefreshIcon },
			{ FFields::WarningText, &UEvacObjectiveWidget::RefreshWarning },
			{ FFields::WarningKind, &UEvacObjectiveWidget::RefreshWarning },
		});
	Refresh();
}

void UEvacObjectiveWidget::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

void UEvacObjectiveWidget::Unbind()
{
	if (IsValid(ViewModel))
	{
		ViewModel->RemoveAllFieldValueChangedDelegates(this);
	}
	ViewModel = nullptr;
}

void UEvacObjectiveWidget::Refresh()
{
	if (IsValid(ViewModel))
	{
		RefreshMission();
		RefreshTimer();
		RefreshCount();
		RefreshIcon();
		RefreshWarning();
	}
}

void UEvacObjectiveWidget::RefreshMission()
{
	UE::Evac::Widgets::ShowOrCollapse(TimerBox, ViewModel->IsHoldTimerVisible());
	const FText& Mission = ViewModel->IsHoldTimerVisible() ? HoldObjective : ViewModel->GetMissionText();
	UE::Evac::Widgets::ShowOrCollapse(MissionBox, !Mission.IsEmpty());
	if (!Mission.EqualTo(ShownMission))
	{
		ShownMission = Mission;
		Entrance.Restart();
	}
	UE::Evac::Widgets::SetText(MissionText, Mission);
}

void UEvacObjectiveWidget::RefreshTimer()
{
	constexpr int32 SecondsPerMinute = 60;
	const int32 Minutes = ViewModel->GetHoldSeconds() / SecondsPerMinute;
	const int32 Seconds = ViewModel->GetHoldSeconds() % SecondsPerMinute;
	HoldSecondsText->SetText(FText::Format(INVTEXT("{0}:{1}"), Minutes, UE::Evac::Widgets::MakeTwoDigits(Seconds)));
}

void UEvacObjectiveWidget::RefreshCount()
{
	using UE::Evac::Widgets::MakeTwoDigits;
	UE::Evac::Widgets::ShowOrCollapse(CountBox, ViewModel->GetObjectiveNumber() > 0);
	const FText Number = MakeTwoDigits(ViewModel->GetObjectiveNumber());
	CountText->SetText(FText::Format(INVTEXT("{0} / {1}"), Number, MakeTwoDigits(ViewModel->GetObjectiveTotal())));
}

void UEvacObjectiveWidget::RefreshIcon()
{
	if (const TObjectPtr<UTexture2D>* Picture = ObjectiveIcons.Find(ViewModel->GetObjectiveIcon()))
	{
		MissionIcon->SetBrushResourceObject(*Picture);
	}
}

void UEvacObjectiveWidget::RefreshWarning()
{
	using namespace UE::Evac::Widgets;
	const EEvacHUDWarning Kind = ViewModel->GetWarningKind();
	const bool bWave = Kind == EEvacHUDWarning::Wave;
	const bool bQuiet = Kind == EEvacHUDWarning::Teammate;
	const bool bHasPlace = bWave || bQuiet || Kind == EEvacHUDWarning::TeammateDown;
	const bool bNotice = bHasPlace && !ViewModel->GetWarningText().IsEmpty();
	ShowOrCollapse(WarningBox, bNotice);
	SetText(WarningText, ViewModel->GetWarningText());
	ShowOrCollapse(WarningPlate, bQuiet);
	ShowOrCollapse(AlarmPlate, !bQuiet);
	if (bWave && bNotice)
	{
		WaveTime = FMath::Max(WaveTime, 0.f);
	}
	else
	{
		WaveTime = -1.f;
		WarningBox->SetRenderOpacity(1.f);
	}
}

void UEvacObjectiveWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	constexpr float EntranceSeconds = 0.55f;
	const FVector2D FromLeft(-38.4, 0.0);
	Entrance.Advance(MissionBox, InDeltaTime, EntranceSeconds, FromLeft);
	BlinkWarning(InDeltaTime);
}

void UEvacObjectiveWidget::BlinkWarning(const float InDeltaTime)
{
	if (WaveTime < 0.f)
	{
		return;
	}
	// How long the warning takes to come in, when its blinking ends and the period of one blink, s, and how far it dims.
	constexpr float AppearSeconds = 0.15f;
	constexpr float BlinkEnd = 2.4f;
	constexpr float BlinkSeconds = 0.75f;
	constexpr float BlinkDepth = 0.4f;
	WaveTime += InDeltaTime;
	float Opacity = 1.f;
	if (WaveTime < AppearSeconds)
	{
		Opacity = WaveTime / AppearSeconds;
	}
	else if (WaveTime < BlinkEnd)
	{
		const float Phase = (WaveTime - AppearSeconds) / BlinkSeconds;
		Opacity = 1.f - BlinkDepth * (0.5f - 0.5f * FMath::Cos(2.f * UE_PI * Phase));
	}
	WarningBox->SetRenderOpacity(Opacity);
}
