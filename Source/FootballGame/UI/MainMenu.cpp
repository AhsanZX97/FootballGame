#include "UI/MainMenu.h"
#include "Engine/Texture2D.h"
#include "UI/StickerButton.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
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

	constexpr float ButtonsTop = 694.f;
	constexpr float ButtonGap = 18.f;

	struct FButtonSizes
	{
		float Width;
		float PlayHeight;
		float SmallHeight;
		int32 PlayText;
		int32 SmallText;
	};
	constexpr FButtonSizes ForMouse = {580.f, 132.f, 98.f, 52, 32};
	constexpr FButtonSizes ForThumbs = {680.f, 164.f, 132.f, 64, 44};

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
		SNew(SScaleBox)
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
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, ButtonsTop, 0.f, 0.f)
				[
					MakeButtons(Args)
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

TSharedRef<SWidget> SMainMenu::MakeButtons(const FArguments& Args)
{
	using StickerLook::Hex;
	const FStickerPaint Gold = {Hex(0xFFDC1A), Hex(0xFFA800), Hex(0xF86800), FLinearColor::White};
	const FStickerPaint Blue = {Hex(0x2BA6FF), Hex(0x0A78DC), Hex(0x0A4E9E), FLinearColor::White};
	const FStickerPaint Green = {Hex(0x7BE04A), Hex(0x35B52F), Hex(0x1C7F22), FLinearColor::White};

	const auto Add = [this](EMainMenuButton Button, const FText& Label, const FStickerPaint& Paint, int32 FontSize, const FSimpleDelegate& OnChosen)
	{
		TSharedRef<SWidget> Widget = SNew(SStickerButton).Label(Label).Paint(Paint).FontSize(FontSize).OnChosen(OnChosen);
		Buttons.Add(Button, Widget);
		return Widget;
	};

	const FButtonSizes& Sizes = Args._Thumbs ? ForThumbs : ForMouse;
	const TSharedRef<SWidget> Play = Add(EMainMenuButton::Play, LOCTEXT("PlayNow", "Play Now"), Gold, Sizes.PlayText, Args._OnPlay);
	const TSharedRef<SWidget> Customize = Add(EMainMenuButton::Customize, LOCTEXT("Customize", "Customize"), Green, Sizes.SmallText, Args._OnCustomize);
	const TSharedRef<SHorizontalBox> SmallButtons = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.45f)[Customize];
	if (!Args._Thumbs)
	{
		SmallButtons->AddSlot().FillWidth(1.f).Padding(ButtonGap, 0.f, 0.f, 0.f)
		[
			Add(EMainMenuButton::Exit, LOCTEXT("Exit", "Exit"), Blue, Sizes.SmallText, Args._OnExit)
		];
	}

	return SNew(SBox)
		.WidthOverride(Sizes.Width)
		.RenderTransform(this, &SMainMenu::PlaceButtons)
		.RenderTransformPivot(FVector2D(0.5, 0.5))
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
	return FReply::Handled().SetUserFocus(GetButton(EMainMenuButton::Play));
}

FReply SMainMenu::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return FReply::Handled();
}

FReply SMainMenu::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() != EKeys::Android_Back)
	{
		return FReply::Unhandled();
	}
	OnExit.ExecuteIfBound();
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
