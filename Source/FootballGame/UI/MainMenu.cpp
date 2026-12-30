#include "UI/MainMenu.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "UI/Coins.h"
#include "UI/StickerButton.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	// The menu is laid out for this size and scaled to fit the window.
	constexpr float DesignWidth = 1920.f;
	constexpr float DesignHeight = 1080.f;

	/** The texture has clear space around the logo, so this is a little bigger than what you see. */
	constexpr float LogoWidth = 1440.f;
	constexpr float LogoHeight = 720.f;
	constexpr float LogoTop = -14.f;

	constexpr float CoinsMargin = 40.f;
	constexpr float ButtonsTop = 694.f;
	constexpr float ButtonGap = 18.f;

	struct FButtonSizes
	{
		float Width;
		float PlayHeight;
		float SmallHeight;
		int32 PlayText;
		int32 SmallText;

		/** The choices of who to play stand side by side. */
		float RivalsWidth;
		int32 RivalText;
		int32 CoinsText;

		/** The buttons in the corners: Settings across from the coins, and Feedback below it. */
		float CornerWidth;
		float CornerHeight;
		int32 CornerText;
	};
	constexpr FButtonSizes ForMouse = {660.f, 132.f, 98.f, 52, 32, 1420.f, 38, 28, 226.f, 86.f, 26};
	constexpr FButtonSizes ForThumbs = {680.f, 164.f, 132.f, 64, 44, 1780.f, 48, 36, 306.f, 124.f, 38};

	const FStickerPaint Gold = {StickerLook::Hex(0xFFDC1A), StickerLook::Hex(0xFFA800), StickerLook::Hex(0xF86800)};
	const FStickerPaint Blue = {StickerLook::Hex(0x2BA6FF), StickerLook::Hex(0x0A78DC), StickerLook::Hex(0x0A4E9E)};
	const FStickerPaint Green = {StickerLook::Hex(0x7BE04A), StickerLook::Hex(0x35B52F), StickerLook::Hex(0x1C7F22)};
	const FStickerPaint Red = {StickerLook::Hex(0xFF7A4A), StickerLook::Hex(0xEE3B2B), StickerLook::Hex(0xA61B18)};

	/** A scale that springs up from nothing, past 1, and settles there. Never quite 0, which Slate could not map the mouse through. */
	double PopIn(double Seconds)
	{
		const double Since = FMath::Max(0.0, Seconds);
		return FMath::Max(0.001, 1.0 - FMath::Exp(-7.0 * Since) * FMath::Cos(11.0 * Since));
	}
}

void SMainMenu::Construct(const FArguments& Args)
{
	OnExit = Args._OnExit;
	Logo.SetResourceObject(Args._Logo);
	Logo.DrawAs = Args._Logo ? ESlateBrushDrawType::Image : ESlateBrushDrawType::NoDrawType;

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SBox).Visibility_Lambda([this]() { return Page == EPage::Front || Page == EPage::Rivals ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			[
				MakeFront(Args)
			]
		]
		+ SOverlay::Slot()
		[
			SAssignNew(Settings, SSettings)
			.Visibility(OnlyOn(EPage::Settings))
			.Thumbs(Args._Thumbs)
			.Volumes(Args._Volumes)
			.OnVolumes(Args._OnVolumes)
			.Reminders(Args._Reminders)
			.OnReminders(Args._OnReminders)
			.OnTutorial(Args._OnTutorial)
			.OnPrivacy(Args._OnPrivacy)
			.OnBack(this, &SMainMenu::Open, EPage::Front)
		]
		+ SOverlay::Slot()
		[
			SAssignNew(Feedback, SFeedback)
			.Visibility(OnlyOn(EPage::Feedback))
			.Thumbs(Args._Thumbs)
			.OnSend(Args._OnFeedback)
			.OnClosed(this, &SMainMenu::Open, EPage::Front)
		]
	];
}

TAttribute<EVisibility> SMainMenu::OnlyOn(EPage Which) const
{
	return TAttribute<EVisibility>::CreateLambda([this, Which]() { return Page == Which ? EVisibility::Visible : EVisibility::Collapsed; });
}

TSharedRef<SWidget> SMainMenu::MakeFront(const FArguments& Args)
{
	const FButtonSizes& Sizes = Args._Thumbs ? ForThumbs : ForMouse;
	const auto Corner = [this, &Sizes](EMainMenuButton Button, const FText& Label, const FStickerPaint& Paint, EPage Opens)
	{
		return SNew(SBox).WidthOverride(Sizes.CornerWidth).HeightOverride(Sizes.CornerHeight)
			[
				Add(Button, Label, Paint, Sizes.CornerText, FSimpleDelegate::CreateSP(this, &SMainMenu::Open, Opens))
			];
	};
	return SNew(SScaleBox)
		.Stretch(EStretch::ScaleToFit)
		[
			SNew(SBox)
			.WidthOverride(DesignWidth)
			.HeightOverride(DesignHeight)
			[
				SNew(SOverlay)
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, LogoTop, 0.f, 0.f)
				[
					MakeLogo()
				]
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(CoinsMargin)
				[
					SNew(SCoins).Coins(Args._Coins).FontSize(Sizes.CoinsText).Plate(true).Visibility(EVisibility::HitTestInvisible)
				]
				+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(CoinsMargin)
				[
					Corner(EMainMenuButton::Settings, LOCTEXT("Settings", "Settings"), Blue, EPage::Settings)
				]
				+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(CoinsMargin)
				[
					Corner(EMainMenuButton::Feedback, LOCTEXT("Feedback", "Feedback"), Green, EPage::Feedback)
				]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, ButtonsTop, 0.f, 0.f)
				[
					SNew(SBox)
					.RenderTransform(this, &SMainMenu::PlaceButtons)
					.RenderTransformPivot(FVector2D(0.5, 0.5))
					[
						SAssignNew(Pages, SWidgetSwitcher)
						+ SWidgetSwitcher::Slot().HAlign(HAlign_Center)[MakeButtons(Args)]
						+ SWidgetSwitcher::Slot().HAlign(HAlign_Center)[MakeRivals(Args)]
					]
				]
			]
		];
}

TSharedRef<SWidget> SMainMenu::MakeLogo() const
{
	constexpr float ShadowDrop = 12.f;

	return SNew(SBox)
		.WidthOverride(LogoWidth)
		.HeightOverride(LogoHeight)
		.Visibility(EVisibility::HitTestInvisible)
		.RenderTransform(this, &SMainMenu::PlaceLogo)
		.RenderTransformPivot(FVector2D(0.5, 0.5))
		[
			SNew(SOverlay)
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

TSharedRef<SWidget> SMainMenu::Add(EMainMenuButton Button, const FText& Label, const FStickerPaint& Paint, int32 FontSize, const FSimpleDelegate& OnChosen, EMenuSound Sound)
{
	const TSharedRef<SWidget> Widget = SNew(SStickerButton).Label(Label).Paint(Paint).FontSize(FontSize).Sound(Sound).OnChosen(OnChosen);
	Buttons.Add(Button, Widget);
	return Widget;
}

TSharedRef<SWidget> SMainMenu::MakeButtons(const FArguments& Args)
{
	const FButtonSizes& Sizes = Args._Thumbs ? ForThumbs : ForMouse;
	const FSimpleDelegate OnPlay = Args._Newcomer ? Args._OnTutorial : FSimpleDelegate::CreateSP(this, &SMainMenu::Open, EPage::Rivals);
	const TSharedRef<SWidget> Play = Add(EMainMenuButton::Play, LOCTEXT("PlayNow", "Play Now"), Gold, Sizes.PlayText, OnPlay);
	const TSharedRef<SWidget> Customize = Add(EMainMenuButton::Customize, LOCTEXT("Customize", "Customize"), Green, Sizes.SmallText, Args._OnCustomize);
	const TSharedRef<SHorizontalBox> SmallButtons = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.8f)[Customize]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(ButtonGap, 0.f, 0.f, 0.f)
		[
			Add(EMainMenuButton::Shop, LOCTEXT("Shop", "Shop"), Red, Sizes.SmallText, Args._OnShop)
		];
	if (!Args._Thumbs)
	{
		SmallButtons->AddSlot().FillWidth(0.9f).Padding(ButtonGap, 0.f, 0.f, 0.f)
		[
			Add(EMainMenuButton::Exit, LOCTEXT("Exit", "Exit"), Blue, Sizes.SmallText, Args._OnExit)
		];
	}

	return SNew(SBox)
		.WidthOverride(Sizes.Width)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).HeightOverride(Sizes.PlayHeight)[Play]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, ButtonGap, 0.f, 0.f)
			[
				SNew(SBox).HeightOverride(Sizes.SmallHeight)[SmallButtons]
			]
		];
}

TSharedRef<SWidget> SMainMenu::MakeRivals(const FArguments& Args)
{
	const FButtonSizes& Sizes = Args._Thumbs ? ForThumbs : ForMouse;
	const auto VsComputer = [this, &Args, &Sizes](EMainMenuButton Button, EMatchMode Mode, const FStickerPaint& Paint)
	{
		const FText Label = FText::Format(LOCTEXT("VsComputer", "{0} vs CPU"), Football::ModeName(Mode));
		return Add(Button, Label, Paint, Sizes.RivalText, FSimpleDelegate::CreateLambda([Chosen = Args._OnVsComputer, Mode]() { Chosen.ExecuteIfBound(Mode); }));
	};
	return SNew(SBox)
		.WidthOverride(Sizes.RivalsWidth)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).HeightOverride(Sizes.PlayHeight)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						VsComputer(EMainMenuButton::VsComputer, EMatchMode::OneVsOne, Gold)
					]
					+ SHorizontalBox::Slot().FillWidth(1.f).Padding(ButtonGap, 0.f, 0.f, 0.f)
					[
						VsComputer(EMainMenuButton::VsComputers, EMatchMode::TwoVsTwo, Green)
					]
					+ SHorizontalBox::Slot().FillWidth(1.f).Padding(ButtonGap, 0.f, 0.f, 0.f)
					[
						Add(EMainMenuButton::VsHuman, LOCTEXT("VsHuman", "Play vs Human"), Red, Sizes.RivalText, Args._OnVsHuman)
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, ButtonGap, 0.f, 0.f)
			[
				SNew(SBox).WidthOverride(Sizes.Width * 0.5f).HeightOverride(Sizes.SmallHeight)
				[
					Add(EMainMenuButton::Back, LOCTEXT("Back", "Back"), Blue, Sizes.SmallText, FSimpleDelegate::CreateSP(this, &SMainMenu::Open, EPage::Front), EMenuSound::Back)
				]
			]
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
	Pages->SetActiveWidgetIndex(IsChoosingRival() ? 1 : 0);
	if (IsShowingFeedback())
	{
		Feedback->Start(TOptional<EMood>());
	}
	FSlateApplication::Get().SetKeyboardFocus(GetFirst());
}

void SMainMenu::Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime)
{
	/** So that the pop is still seen when the first frame after loading is a slow one. */
	constexpr double LongestStep = 1.0 / 30.0;

	SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
	Age += FMath::Min<double>(DeltaTime, LongestStep);
}

TOptional<FSlateRenderTransform> SMainMenu::PlaceLogo() const
{
	constexpr double Bob = 5.0;
	constexpr double Tilt = 0.7;

	const FQuat2D Turn(FMath::DegreesToRadians(Tilt * FMath::Sin(Age * 1.1)));
	return FSlateRenderTransform(Concatenate(FScale2D(PopIn(Age)), Turn), FVector2D(0.0, Bob * FMath::Sin(Age * 1.7)));
}

TOptional<FSlateRenderTransform> SMainMenu::PlaceButtons() const
{
	constexpr double Delay = 0.25;
	return FSlateRenderTransform(PopIn(Age - Delay));
}

FReply SMainMenu::OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event)
{
	return FReply::Handled().SetUserFocus(GetFirst());
}

FReply SMainMenu::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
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
