#include "UI/Frontend/EvacGameEntryWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "UI/Common/EvacWidgetHelpers.h"

#define LOCTEXT_NAMESPACE "EvacMenu"

namespace EvacGameEntryWidget
{
	/** A ping below these values, ms, lights four, three or two signal bars. A slower one lights a single bar. */
	constexpr int32 FourBarsPing = 30;
	constexpr int32 ThreeBarsPing = 60;
	constexpr int32 TwoBarsPing = 120;

	int32 GetLitBars(const int32 PingMs)
	{
		if (PingMs < FourBarsPing)
		{
			return 4;
		}
		if (PingMs < ThreeBarsPing)
		{
			return 3;
		}
		return PingMs < TwoBarsPing ? 2 : 1;
	}
}

void UEvacGameEntryWidget::SetGame(const FString& HostName, const int32 PingMs)
{
	UE::Evac::Widgets::SetText(HostNameText, FText::FromString(HostName));
	UE::Evac::Widgets::SetText(PingText, FText::Format(LOCTEXT("PingMs", "{0} ms"), PingMs));
	const int32 Lit = EvacGameEntryWidget::GetLitBars(PingMs);
	const TObjectPtr<UImage> Bars[] = { PingBar0, PingBar1, PingBar2, PingBar3 };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Bars); ++Index)
	{
		Bars[Index]->SetColorAndOpacity(Index < Lit ? BarLitColor : BarOffColor);
	}
}

#undef LOCTEXT_NAMESPACE
