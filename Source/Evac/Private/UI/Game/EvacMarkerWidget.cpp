#include "UI/Game/EvacMarkerWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "UI/Common/EvacWidgetHelpers.h"

void UEvacMarkerWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	// How far the marker bobs up and down, and the period of one bob, s.
	constexpr double FloatReach = 3.5;
	constexpr double FloatSeconds = 2.8;

	// Duration of one ring, s, and its scale at the start and at the end.
	constexpr double PingSeconds = 2.2;
	constexpr float PingFrom = 0.85f;
	constexpr float PingTo = 1.7f;

	Super::NativeTick(MyGeometry, InDeltaTime);
	const double Now = FPlatformTime::Seconds();
	Column->SetRenderTranslation(FVector2D(0.0, -FloatReach * FMath::Cos(Now * 2.0 * UE_PI / FloatSeconds)));
	const float Share = static_cast<float>(FMath::Fmod(Now, PingSeconds) / PingSeconds);
	const float Eased = 1.f - FMath::Square(1.f - Share);
	Ping->SetRenderScale(FVector2D(FMath::Lerp(PingFrom, PingTo, Eased)));
	Ping->SetRenderOpacity(1.f - Eased);
}

void UEvacMarkerWidget::SetMarker(const FText& Name, const int32 Meters, const FName IconName)
{
	UE::Evac::Widgets::SetText(NameText, FText::Format(NameFormat, Name));
	UE::Evac::Widgets::SetText(DistText, FText::Format(NSLOCTEXT("EvacHUD", "Meters", "{0} m"), Meters));
	if (const TObjectPtr<UTexture2D>* Texture = IconTextures.Find(IconName))
	{
		Icon->SetBrushFromTexture(*Texture);
	}
}
