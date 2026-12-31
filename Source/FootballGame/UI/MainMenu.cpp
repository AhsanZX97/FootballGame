#include "UI/MainMenu.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "UI/Coins.h"
#include "UI/OnlineLook.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	// All in 1080p pixels.
	constexpr float DesignHeight = 1080.f;
	constexpr float Margin = 48.f;
	constexpr float CoinsMargin = 40.f;

	/** The texture has clear space around the logo, which is left out: where the logo is in it, from 0 to 1, and its size. */
	const FBox2f LogoInTexture(FVector2f(286.f / 2048.f, 77.f / 1024.f), FVector2f(1762.f / 2048.f, 947.f / 1024.f));
	const FVector2D LogoSize(1476.0, 870.0);

	/** It is as big as there is room for between the buttons and the player, but no taller than this. */
	constexpr float LogoTallest = 620.f;
	constexpr float LogoMiddle = 470.f;
	constexpr float LogoGap = 26.f;

	struct FMenuSizes
	{
		float Width;
		float PlayHeight;
		float Height;
		float Gap;
		int32 PlayText;
		int32 Text;
		int32 CoinsText;

		/** How many there are on the front page. */
		int32 MostButtons;
	};
	constexpr FMenuSizes ForMouse = {460.f, 150.f, 108.f, 18.f, 60, 36, 28, 6};
	constexpr FMenuSizes ForThumbs = {530.f, 190.f, 146.f, 20.f, 76, 44, 36, 5};

	/** A scale that springs up from nothing, past 1, and settles there. Never quite 0, which Slate could not map the mouse through. */
	double PopIn(double Seconds)
	{
		const double Since = FMath::Max(0.0, Seconds);
		return FMath::Max(0.001, 1.0 - FMath::Exp(-7.0 * Since) * FMath::Cos(11.0 * Since));
	}

	/** How far off something sliding in still is: 1 at first, then a little past 0 and back. */
	double SlideIn(double Seconds)
	{
		const double Since = FMath::Max(0.0, Seconds);
		return FMath::Exp(-12.0 * Since) * FMath::Cos(10.0 * Since);
	}
}

void SMainMenu::Construct(const FArguments& Args)
{
	const FMenuSizes& Sizes = Args._Thumbs ? ForThumbs : ForMouse;
	OnExit = Args._OnExit;
	OnTapped = Args._OnTapped;
	Logo.SetResourceObject(Args._Logo);
	Logo.DrawAs = Args._Logo ? ESlateBrushDrawType::Image : ESlateBrushDrawType::NoDrawType;
	Logo.SetUVRegion(LogoInTexture);
	Logo.ImageSize = LogoSize;

	const TSharedRef<SWidget> SettingsPage = SAssignNew(Settings, SSettings)
		.Thumbs(Args._Thumbs)
		.Volumes(Args._Volumes)
		.OnVolumes(Args._OnVolumes)
		.Reminders(Args._Reminders)
		.OnReminders(Args._OnReminders)
		.OnTutorial(Args._OnTutorial)
		.OnPrivacy(Args._OnPrivacy)
		.OnBack(this, &SMainMenu::Open, EPage::Front);
	const TSharedRef<SWidget> FeedbackPage = SAssignNew(Feedback, SFeedback)
		.Thumbs(Args._Thumbs)
		.Bare(true)
		.OnSend(Args._OnFeedback)
		.OnClosed(this, &SMainMenu::Open, EPage::Front);

	constexpr float PlayerRoom = PlayerFromRight + PlayerHalfWidth;
	ChildSlot
	[
		LockerLook::FitScreen(FLockerSizes::For(Args._Thumbs), SNew(SOverlay)
			+ SOverlay::Slot().Padding(Margin + Sizes.Width + LogoGap, LogoMiddle - LogoTallest * 0.5f, PlayerRoom + LogoGap, DesignHeight - LogoMiddle - LogoTallest * 0.5f)
			[
				MakeLogo()
			]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(CoinsMargin)
			[
				SNew(SCoins).Coins(Args._Coins).FontSize(Sizes.CoinsText).Plate(true).Visibility(EVisibility::HitTestInvisible)
			]
			+ SOverlay::Slot().HAlign(HAlign_Left).Padding(Margin, 0.f, 0.f, 0.f)
			[
				// In the order of EPage.
				SAssignNew(Pages, SWidgetSwitcher)
				+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center)[MakeFront(Args)]
				+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center)[MakeRivals(Args)]
				+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center)[Sliding(SettingsPage)]
				+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center)[Sliding(FeedbackPage)]
			])
	];
}

TSharedRef<SWidget> SMainMenu::MakeLogo()
{
	constexpr float ShadowDrop = 12.f;

	return SNew(SScaleBox)
		.Stretch(EStretch::ScaleToFit)
		.Visibility_Lambda([this]() { return Page == EPage::Front || Page == EPage::Rivals ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
		[
			SAssignNew(LogoBox, SOverlay)
			.RenderTransform(this, &SMainMenu::PlaceLogo)
			.RenderTransformPivot(FVector2D(0.5, 0.5))
			+ SOverlay::Slot()
			[
				SNew(SImage)
				.Image(&Logo)
				.ColorAndOpacity(FLinearColor::Black.CopyWithNewOpacity(0.4f))
				.RenderTransform(FSlateRenderTransform(FVector2D(0.0, ShadowDrop)))
			]
			+ SOverlay::Slot()
			[
				SNew(SImage).Image(&Logo)
			]
		];
}

TSharedRef<SWidget> SMainMenu::MakeFront(const FArguments& Args)
{
	const auto Opens = [this](EPage Which) { return FSimpleDelegate::CreateSP(this, &SMainMenu::Open, Which); };
	TArray<FEntry> Entries = {
		{EMainMenuButton::Play, LOCTEXT("Play", "Play"), Args._Newcomer ? Args._OnTutorial : Opens(EPage::Rivals)},
		{EMainMenuButton::Customize, LOCTEXT("Customize", "Customize"), Args._OnCustomize},
		{EMainMenuButton::Shop, LOCTEXT("Shop", "Shop"), Args._OnShop},
		{EMainMenuButton::Settings, LOCTEXT("Settings", "Settings"), Opens(EPage::Settings)},
		{EMainMenuButton::Feedback, LOCTEXT("Feedback", "Feedback"), Opens(EPage::Feedback)}};
	if (!Args._Thumbs)
	{
		Entries.Add({EMainMenuButton::Exit, LOCTEXT("Exit", "Exit"), Args._OnExit});
	}
	return MakeColumn(Args, Entries);
}

TSharedRef<SWidget> SMainMenu::MakeRivals(const FArguments& Args)
{
	const auto VsComputer = [&Args](EMainMenuButton Button, EMatchMode Mode) -> FEntry
	{
		return {Button, FText::Format(LOCTEXT("VsComputer", "{0} vs CPU"), Football::ModeName(Mode)), FSimpleDelegate::CreateLambda([Chosen = Args._OnVsComputer, Mode]() { Chosen.ExecuteIfBound(Mode); })};
	};
	return MakeColumn(Args, {
		VsComputer(EMainMenuButton::VsComputer, EMatchMode::OneVsOne),
		VsComputer(EMainMenuButton::VsComputers, EMatchMode::TwoVsTwo),
		{EMainMenuButton::VsHuman, LOCTEXT("VsHuman", "Play vs Human"), Args._OnVsHuman},
		{EMainMenuButton::Back, LOCTEXT("Back", "Back"), FSimpleDelegate::CreateSP(this, &SMainMenu::Open, EPage::Front), EMenuSound::Back}});
}

TSharedRef<SWidget> SMainMenu::MakeColumn(const FArguments& Args, TConstArrayView<FEntry> Entries)
{
	const FMenuSizes& Sizes = Args._Thumbs ? ForThumbs : ForMouse;
	const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox);
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		const FEntry& Entry = Entries[Index];
		const bool bFirst = Index == 0;
		const TSharedRef<SWidget> Button = SNew(SStickerButton)
			.Label(Entry.Label)
			.Paint(bFirst ? OnlineLook::Gold : OnlineLook::Blue)
			.FontSize(bFirst && Entry.Button == EMainMenuButton::Play ? Sizes.PlayText : Sizes.Text)
			.Sound(Entry.Sound)
			.OnChosen(Entry.OnChosen);
		Buttons.Add(Entry.Button, Button);
		Column->AddSlot().AutoHeight().Padding(0.f, bFirst ? 0.f : Sizes.Gap, 0.f, 0.f)
		[
			Sliding(SNew(SBox).HeightOverride(bFirst ? Sizes.PlayHeight : Sizes.Height)[Button], Index)
		];
	}
	return SNew(SBox)
		.WidthOverride(Sizes.Width)
		.HeightOverride(Sizes.PlayHeight + (Sizes.Height + Sizes.Gap) * (Sizes.MostButtons - 1))
		.VAlign(VAlign_Top)
		[
			Column
		];
}

TSharedRef<SWidget> SMainMenu::Sliding(const TSharedRef<SWidget>& Content, int32 Order)
{
	/** Further than the widest column, so that it starts off the screen. */
	constexpr double Distance = 640.0;
	constexpr double Delay = 0.04;

	return SNew(SBox)
		.RenderTransform_Lambda([this, Order]() -> TOptional<FSlateRenderTransform>
		{
			return FSlateRenderTransform(FVector2D(-Distance * SlideIn(PageAge - Delay * Order), 0.0));
		})
		[
			Content
		];
}

TSharedRef<SWidget> SMainMenu::GetFirst() const
{
	switch (Page)
	{
	case EPage::Settings: return Settings->GetDial(EVolume::Music);
	case EPage::Feedback: return Feedback.ToSharedRef();
	case EPage::Rivals: return GetButton(EMainMenuButton::VsComputer);
	default: return GetButton(EMainMenuButton::Play);
	}
}

void SMainMenu::Open(EPage NewPage)
{
	Page = NewPage;
	PageAge = 0.0;
	Pages->SetActiveWidgetIndex(static_cast<int32>(Page));
	if (IsShowingFeedback())
	{
		Feedback->Start(TOptional<EMood>());
	}
	FSlateApplication::Get().SetKeyboardFocus(GetFirst());
}

void SMainMenu::Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime)
{
	/** So that everything is still seen to come in when the first frame after loading is a slow one. */
	constexpr double LongestStep = 1.0 / 30.0;

	SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
	const double Step = FMath::Min<double>(DeltaTime, LongestStep);
	Age += Step;
	PageAge += Step;
}

TOptional<FSlateRenderTransform> SMainMenu::PlaceLogo() const
{
	constexpr double Bob = 5.0;
	constexpr double Tilt = 0.7;

	const FQuat2D Turn(FMath::DegreesToRadians(Tilt * FMath::Sin(Age * 1.1)));
	return FSlateRenderTransform(Concatenate(FScale2D(PopIn(Age)), Turn), FVector2D(0.0, Bob * FMath::Sin(Age * 1.7)));
}

FReply SMainMenu::OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event)
{
	return FReply::Handled().SetUserFocus(GetFirst());
}

FReply SMainMenu::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	OnTapped.ExecuteIfBound(FVector2D(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()) / Geometry.GetLocalSize()));
	return FReply::Handled();
}

FReply SMainMenu::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const bool bBack = Event.GetKey() == EKeys::Android_Back;
	if (Page != EPage::Front && (bBack || Event.GetKey() == EKeys::Escape))
	{
		MenuSound::Play(EMenuSound::Back);
		Open(EPage::Front);
		return FReply::Handled();
	}
	if (bBack)
	{
		OnExit.ExecuteIfBound();
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

#undef LOCTEXT_NAMESPACE
