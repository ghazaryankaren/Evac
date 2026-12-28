#include "UI/Frontend/EvacSurvivorCardWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "UI/Common/EvacWidgetHelpers.h"

void UEvacSurvivorCardWidget::SetCard(const FText& SurvivorName, const FText& Player, const FHolder& Holder,
	UTexture2D* Face /*= nullptr*/)
{
	SetLabel(SurvivorName);
	if (IsValid(Face) && Portrait->GetBrush().GetResourceObject() != Face)
	{
		Portrait->SetBrushResourceObject(Face);
	}
	PlayerText->SetText(Player);
	PlayerText->SetColorAndOpacity(FSlateColor(Holder.bMine ? PlayerOwnColor : PlayerColor));
	UE::Evac::Widgets::ShowOrCollapse(TagYou, Holder.bMine);
	UE::Evac::Widgets::ShowOrCollapse(TagReady, !Holder.bFree && Holder.bReady);
	UE::Evac::Widgets::ShowOrCollapse(TagBot, Holder.bFree);
	UE::Evac::Widgets::ShowOrCollapse(TagHost, !Holder.bMine && !Holder.bFree && Holder.bHost);
	UE::Evac::Widgets::ShowOrCollapse(OwnMark, Holder.bMine);
}
