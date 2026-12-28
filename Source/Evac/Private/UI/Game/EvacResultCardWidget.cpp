#include "UI/Game/EvacResultCardWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "EvacUIText.h"
#include "UI/Common/EvacWidgetHelpers.h"

#define LOCTEXT_NAMESPACE "EvacResults"

void UEvacResultCardWidget::SetResult(const FEvacResultsColumn& Result)
{
	UE::Evac::Widgets::SetText(SurvivorText, Result.SurvivorName);
	UE::Evac::Widgets::SetText(PlayerText, Result.bBot ? UE_EVAC_UI_TEXT("Tag.Bot") : Result.PlayerName);
	UE::Evac::Widgets::ShowOrCollapse(OwnMark, Result.bOwn);
	UE::Evac::Widgets::ShowOrCollapse(OtherMark, !Result.bOwn);
	if (Result.Portrait.IsValid())
	{
		Portrait->SetBrushResourceObject(Result.Portrait.Get());
	}
	Shown = Result;
	CountTime = CountSeconds > 0.f ? 0.f : -1.f;
	ShowNumbers(CountTime < 0.f ? 1.f : 0.f);
}

void UEvacResultCardWidget::ShowNumbers(const float Share)
{
	UE::Evac::Widgets::SetText(KillsText, FText::AsNumber(FMath::RoundToInt(Share * Shown.Kills)));
	UE::Evac::Widgets::SetText(LiftsText, FText::AsNumber(FMath::RoundToInt(Share * Shown.Lifts)));
	UE::Evac::Widgets::SetText(FallsText, FText::AsNumber(FMath::RoundToInt(Share * Shown.Falls)));
	// A survivor who never fired has no accuracy: "0%" would read as missing every shot.
	const FText Percent = FText::Format(LOCTEXT("CardAccuracy", "{0}%"), FMath::RoundToInt(Share * Shown.Accuracy));
	UE::Evac::Widgets::SetText(AccuracyText, Shown.Accuracy < 0 ? INVTEXT("-") : Percent);
}

void UEvacResultCardWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (CountTime < 0.f)
	{
		return;
	}
	CountTime += InDeltaTime;
	const float Progress = FMath::Clamp((CountTime - CountDelay) / CountSeconds, 0.f, 1.f);
	// The numbers count quickly at first and slow down toward the end.
	constexpr float SlowdownPower = 3.f;
	ShowNumbers(1.f - FMath::Pow(1.f - Progress, SlowdownPower));
	if (Progress >= 1.f)
	{
		CountTime = -1.f;
	}
}

#undef LOCTEXT_NAMESPACE
