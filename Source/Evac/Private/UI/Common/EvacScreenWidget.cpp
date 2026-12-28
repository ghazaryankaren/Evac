#include "UI/Common/EvacScreenWidget.h"

#include "Blueprint/WidgetTree.h"
#include "CommonInputModeTypes.h"
#include "CommonInputSubsystem.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Evac.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Frontend/EvacFrontendHUD.h"
#include "Frontend/EvacMenuSceneComponent.h"
#include "GameFramework/PlayerController.h"
#include "Input/UIActionBindingHandle.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/Common/EvacButtonWidget.h"
#include "UI/Common/EvacHintButtonWidget.h"
#include "UI/Common/EvacInputHintsWidget.h"
#include "UI/Common/EvacMenuStyle.h"
#include "UI/Common/EvacRootLayoutWidget.h"
#include "UI/Common/EvacTitleFit.h"
#include "UI/Common/EvacWidgetHelpers.h"

namespace EvacScreenWidget
{
	/** How long the bottom row takes to rise and the picture to appear, s. */
	constexpr float FootSeconds = 0.55f;
	constexpr float SmokeSeconds = 0.64f;

	constexpr float OutroSeconds = 0.12f;

	/** The picture moves against the cursor by this fraction of the cursor's distance from the center, at this speed. */
	const FVector2D SceneShiftShare(0.014, 0.016);
	constexpr float SceneShiftSpeed = 4.f;
}

UEvacScreenWidget::UEvacScreenWidget()
{
	bIsBackHandler = true;
}

void UEvacScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// Otherwise a click on the background would focus the game's viewport, and the keys would stop working in the menu.
	SetIsFocusable(true);
	if (IsValid(Hints))
	{
		SetupHints();
	}
}

void UEvacScreenWidget::SetRoot(UEvacRootLayoutWidget* InRoot)
{
	Root = InRoot;
}

bool UEvacScreenWidget::ShouldShowFocus() const
{
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer());
	return bKeysInUse || (IsValid(Input) && Input->GetCurrentInputType() == ECommonInputType::Gamepad);
}

FReply UEvacScreenWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// A repeat belongs to the press that opened this screen.
	if (!bKeysInUse && !InKeyEvent.IsRepeat())
	{
		bKeysInUse = true;
		if (UEvacButtonWidget* Button = Cast<UEvacButtonWidget>(LastFocused.Get()))
		{
			Button->RefreshLook();
		}
	}
	if (InKeyEvent.IsRepeat() && FSlateApplication::Get().GetNavigationActionFromKey(InKeyEvent) == EUINavigationAction::Accept)
	{
		// The focused button would treat it as a press, so releasing a key held since the loading screen would start the match.
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

UImage* UEvacScreenWidget::GetSceneImage() const
{
	const UWidget* Picture = GetScenePicture();
	if (!IsValid(Picture) || !IsValid(WidgetTree))
	{
		return nullptr;
	}
	return Cast<UImage>(WidgetTree->FindWidget(FName(*(Picture->GetName() + TEXT("Image")))));
}

UGameViewportClient* UEvacScreenWidget::GetGameView() const
{
	const UWorld* World = GetWorld();
	return IsValid(World) ? World->GetGameViewport() : nullptr;
}

UEvacRootLayoutWidget* UEvacScreenWidget::GetRootLayout() const
{
	return Root.Get();
}

void UEvacScreenWidget::SetIntro(const float Seconds, const float Shift)
{
	IntroSeconds = Seconds;
	IntroShift = Shift;
}

void UEvacScreenWidget::SetUpAsDialog()
{
	PanelFrom = FVector2D(0.0, UE::Evac::Menu::RiseDistance);
	PanelSeconds = UE::Evac::Menu::DialogSeconds;
	TitleWidth = UE::Evac::Menu::DialogTitleWidth;
}

void UEvacScreenWidget::ShowIntro(const float Seconds)
{
	UE::Evac::Widgets::ShowEntrance(Panel, Seconds / PanelSeconds, PanelFrom);
	UE::Evac::Widgets::ShowEntrance(Foot, Seconds / EvacScreenWidget::FootSeconds, FVector2D(0.0, UE::Evac::Menu::RiseDistance));
	UImage* Picture = ShouldOpenThroughSmoke() ? GetSceneImage() : nullptr;
	if (UMaterialInstanceDynamic* Smoke = IsValid(Picture) ? Picture->GetDynamicMaterial() : nullptr)
	{
		Smoke->SetScalarParameterValue(TEXT("Entry"), FMath::Clamp(Seconds / EvacScreenWidget::SmokeSeconds, 0.f, 1.f));
	}
}

float UEvacScreenWidget::GetIntroLength() const
{
	float Length = IntroSeconds;
	Length = IsValid(Panel) ? FMath::Max(Length, PanelSeconds) : Length;
	Length = IsValid(Foot) ? FMath::Max(Length, EvacScreenWidget::FootSeconds) : Length;
	const bool bSmoke = ShouldOpenThroughSmoke() && IsValid(GetScenePicture());
	return bSmoke ? FMath::Max(Length, EvacScreenWidget::SmokeSeconds) : Length;
}

bool UEvacScreenWidget::HasMovingParts() const
{
	return IsValid(Panel) || IsValid(Foot);
}

bool UEvacScreenWidget::IsWholeAtOnce() const
{
	return ShouldKeepPicture() || (ShouldOpenThroughSmoke() && IsValid(GetSceneImage()));
}

void UEvacScreenWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	IntroTime = GetIntroStart();
	OutroTime = -1.f;
	bKeysInUse = false;
	SetRenderOpacity(IsWholeAtOnce() ? 1.f : 0.f);
	SetRenderTranslation(FVector2D(HasMovingParts() ? 0.f : -IntroShift, 0.f));
	ShowIntro(IntroTime);
	FitTitle();
	UE_LOG(LogEvac, Log, TEXT("Menu: %s opens"), *GetName());
	const FName Camera = GetSceneCamera();
	// Null during a match, which has no scene behind the menus.
	const AEvacFrontendHUD* Frontend = AEvacFrontendHUD::Get(GetOwningPlayer());
	if (!Camera.IsNone() && IsValid(Frontend))
	{
		Frontend->GetScene()->ViewCamera(Camera);
	}
}

void UEvacScreenWidget::NativeOnDeactivated()
{
	Super::NativeOnDeactivated();
	if (!ShouldHideWorld())
	{
		return;
	}
	// Another screen with a picture turns world rendering off again in its own tick.
	if (UGameViewportClient* View = GetGameView())
	{
		View->bDisableWorldRendering = false;
	}
}

void UEvacScreenWidget::Close()
{
	if (OutroTime >= 0.f || !IsActivated())
	{
		return;
	}
	UE_LOG(LogEvac, Log, TEXT("Menu: %s closes"), *GetName());
	IntroTime = -1.f;
	OutroTime = 0.f;
}

void UEvacScreenWidget::FitTitle()
{
	if (!IsValid(WidgetTree))
	{
		return;
	}
	UTextBlock* Title = WidgetTree->FindWidget<UTextBlock>(TEXT("TitleText"));
	if (!IsValid(Title) || Title->GetText().ToString() == TitleFitted)
	{
		return;
	}
	TitleFitted = Title->GetText().ToString();
	if (!TitleFont.HasValidFont())
	{
		TitleFont = Title->GetFont();
	}
	FSlateFontInfo Font = TitleFont;
	FEvacTitleFit Fit;
	const FString Words = Title->GetText().ToUpper().ToString();
	if (FEvacTitleFit::HasCyrillic(Words))
	{
		Font.LetterSpacing = 0;
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		Fit = FEvacTitleFit::Get(Measure->Measure(Words, Font).X, TitleWidth);
		Font.Size = TitleFont.Size * Fit.Size;
	}
	Title->SetFont(Font);
	Title->SetRenderTransformPivot(FVector2D(0.0, 0.5));
	Title->SetRenderScale(FVector2D(Fit.Squeeze, 1.0));
}

void UEvacScreenWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	FitTitle();
	UpdateWorldRendering();
	MoveScene(MyGeometry, InDeltaTime);
	GiveWaitingFocus();
	if (OutroTime >= 0.f)
	{
		AdvanceOutro(InDeltaTime);
	}
	else if (IntroTime >= 0.f)
	{
		AdvanceIntro(InDeltaTime);
	}
}

void UEvacScreenWidget::UpdateWorldRendering()
{
	if (!ShouldHideWorld() || !IsActivated())
	{
		return;
	}
	if (UGameViewportClient* View = GetGameView())
	{
		View->bDisableWorldRendering = OutroTime < 0.f;
	}
}

void UEvacScreenWidget::MoveScene(const FGeometry& MyGeometry, const float DeltaTime)
{
	UWidget* Picture = IsActivated() ? GetScenePicture() : nullptr;
	if (!IsValid(Picture))
	{
		return;
	}
	const FVector2D Size = MyGeometry.GetLocalSize();
	const FVector2D Mouse = MyGeometry.AbsoluteToLocal(FSlateApplication::Get().GetCursorPos());
	const bool bOver = Mouse.X >= 0.0 && Mouse.Y >= 0.0 && Mouse.X <= Size.X && Mouse.Y <= Size.Y;
	const FVector2D Wanted = bOver ? (Size * 0.5 - Mouse) * EvacScreenWidget::SceneShiftShare : FVector2D::ZeroVector;
	SceneShift = FMath::Vector2DInterpTo(SceneShift, Wanted, DeltaTime, EvacScreenWidget::SceneShiftSpeed);
	Picture->SetRenderTranslation(SceneShift);
}

void UEvacScreenWidget::GiveWaitingFocus()
{
	if (!bFocusNext)
	{
		return;
	}
	bFocusNext = false;
	UWidget* Target = FocusNext.IsValid() ? FocusNext.Get() : GetButtonToRefocus();
	if (IsValid(Target) && IsActivated() && !IsClosing())
	{
		Target->SetFocus();
	}
}

void UEvacScreenWidget::AdvanceOutro(const float DeltaTime)
{
	OutroTime += DeltaTime;
	const float Alpha = FMath::Clamp(OutroTime / EvacScreenWidget::OutroSeconds, 0.f, 1.f);
	SetRenderOpacity(1.f - Alpha);
	if (Alpha >= 1.f)
	{
		OutroTime = -1.f;
		DeactivateWidget();
	}
}

void UEvacScreenWidget::AdvanceIntro(const float DeltaTime)
{
	constexpr float ShortestIntro = 0.01f;
	IntroTime += UE::Evac::Widgets::LimitEntranceStep(DeltaTime);
	const float Eased = EaseIntro(FMath::Clamp(IntroTime / FMath::Max(IntroSeconds, ShortestIntro), 0.f, 1.f));
	// If the picture appears by itself, the rest of the screen is there from the start.
	SetRenderOpacity(IsWholeAtOnce() ? 1.f : Eased);
	SetRenderTranslation(FVector2D(HasMovingParts() ? 0.f : -IntroShift * (1.f - Eased), 0.f));
	ShowIntro(IntroTime);
	if (IntroTime >= GetIntroLength())
	{
		IntroTime = -1.f;
		OnIntroDone();
	}
}

UWidget* UEvacScreenWidget::GetFocusAfterClickAway() const
{
	UWidget* Target = GetDesiredFocusTarget();
	const bool bTakesFocus = IsValid(Target) && !Target->IsA<UEditableTextBox>();
	return bTakesFocus ? Target : nullptr;
}

UWidget* UEvacScreenWidget::GetButtonToRefocus() const
{
	UWidget* Target = LastFocused.Get();
	if (!IsValid(Target) || !Target->IsVisible() || !Target->GetIsEnabled())
	{
		Target = GetFocusAfterClickAway();
	}
	return Target != this ? Target : nullptr;
}

void UEvacScreenWidget::FocusLater(UWidget* Target /*= nullptr*/)
{
	FocusNext = Target;
	bFocusNext = true;
}

FReply UEvacScreenWidget::NativeOnFocusReceived(const FGeometry& InGeometry, const FFocusEvent& InFocusEvent)
{
	const FReply Reply = Super::NativeOnFocusReceived(InGeometry, InFocusEvent);
	if (Reply.IsEventHandled() || !IsActivated() || IsClosing())
	{
		return Reply;
	}
	UWidget* Target = GetButtonToRefocus();
	const TSharedPtr<SWidget> TargetWidget = IsValid(Target) ? Target->GetCachedWidget() : nullptr;
	if (!TargetWidget.IsValid())
	{
		return Reply;
	}
	UE_LOG(LogEvac, Log, TEXT("Menu: a click on the background of %s, the focus back to %s"), *GetName(), *Target->GetName());
	return FReply::Handled().SetUserFocus(TargetWidget.ToSharedRef(), InFocusEvent.GetCause());
}

UEvacHintButtonWidget* UEvacScreenWidget::AddHint(const EEvacHintKey Key, const FText& Text)
{
	return IsValid(Hints) ? Hints->AddHint(Key, Text, EEvacHintUse::Reminder) : nullptr;
}

void UEvacScreenWidget::AddBackHint(const FText& Text)
{
	if (UEvacHintButtonWidget* Back = IsValid(Hints) ? Hints->AddHint(EEvacHintKey::Back, Text, EEvacHintUse::Button) : nullptr)
	{
		Back->OnClicked().AddUObject(this, &UEvacScreenWidget::HandleBackAction);
	}
}

TOptional<FUIInputConfig> UEvacScreenWidget::GetDesiredInputConfig() const
{
	// The mouse is free and the game gets no input.
	return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture);
}

FReply UEvacScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (IsClosing())
	{
		// A fading screen ignores a second back press and its buttons.
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

bool UEvacScreenWidget::NativeOnHandleBackAction()
{
	Close();
	return true;
}
