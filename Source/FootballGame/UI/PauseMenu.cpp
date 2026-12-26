#include "UI/PauseMenu.h"
#include "Brushes/SlateColorBrush.h"
#include "UI/StickerButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	// Laid out for this size and scaled to fit the window, like the main menu.
	constexpr float DesignWidth = 1920.f;
	constexpr float DesignHeight = 1080.f;

	constexpr int32 TitleText = 96;
	constexpr float TitleGap = 44.f;
	constexpr float ButtonGap = 24.f;

	struct FPauseSizes
	{
		float Width;
		float Height;
		int32 Text;
	};
	constexpr FPauseSizes ForMouse = {520.f, 112.f, 40};
	constexpr FPauseSizes ForThumbs = {680.f, 150.f, 54};
}

void SPauseMenu::Construct(const FArguments& Args)
{
	using StickerLook::Hex;
	static const FSlateColorBrush Shade(StickerLook::Ink.CopyWithNewOpacity(0.6f));
	const FStickerPaint Gold = {Hex(0xFFDC1A), Hex(0xFFA800), Hex(0xF86800), FLinearColor::White};
	const FStickerPaint Green = {Hex(0x7BE04A), Hex(0x35B52F), Hex(0x1C7F22), FLinearColor::White};
	const FStickerPaint Blue = {Hex(0x2BA6FF), Hex(0x0A78DC), Hex(0x0A4E9E), FLinearColor::White};

	OnResume = Args._OnResume;
	SetCursor(EMouseCursor::Default);

	const FPauseSizes& Sizes = Args._Thumbs ? ForThumbs : ForMouse;
	const auto Add = [this, &Sizes](EPauseMenuButton Button, const FText& Label, const FStickerPaint& Paint, EMenuSound Sound, const FSimpleDelegate& OnChosen)
	{
		const TSharedRef<SWidget> Widget = SNew(SStickerButton).Label(Label).Paint(Paint).FontSize(Sizes.Text).Sound(Sound).OnChosen(OnChosen);
		Buttons.Add(Button, Widget);
		return SNew(SBox).WidthOverride(Sizes.Width).HeightOverride(Sizes.Height)[Widget];
	};

	const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, TitleGap)
		[
			StickerLook::Lettering(Args._Online ? LOCTEXT("StillGoing", "Still playing!") : LOCTEXT("Paused", "Paused"), TitleText, FLinearColor::White)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			Add(EPauseMenuButton::Resume, LOCTEXT("KeepPlaying", "Keep Playing"), Gold, EMenuSound::Press, Args._OnResume)
		];
	const auto AddBelow = [&Column](const TSharedRef<SWidget>& Button)
	{
		Column->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, ButtonGap, 0.f, 0.f)[Button];
	};
	if (Args._OnLobby.IsBound())
	{
		AddBelow(Add(EPauseMenuButton::Lobby, LOCTEXT("ToLobby", "Back to Lobby"), Green, EMenuSound::Back, Args._OnLobby));
	}
	AddBelow(Add(EPauseMenuButton::MainMenu, Args._Online ? LOCTEXT("LeaveMatch", "Leave") : LOCTEXT("MainMenu", "Main Menu"), Blue, EMenuSound::Back, Args._OnMainMenu));
	AddBelow(SNew(SBox).WidthOverride(Sizes.Width)
		[
			SAssignNew(Dials, SVolumeDials).Thumbs(Args._Thumbs).Volumes(Args._Volumes).OnChanged(Args._OnVolumes)
		]);

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(&Shade)
		.Padding(0.f)
		[
			SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFit)
			[
				SNew(SBox)
				.WidthOverride(DesignWidth)
				.HeightOverride(DesignHeight)
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				[
					Column
				]
			]
		]
	];
}

FReply SPauseMenu::OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event)
{
	return FReply::Handled().SetUserFocus(GetButton(EPauseMenuButton::Resume));
}

FReply SPauseMenu::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return FReply::Handled();
}

FReply SPauseMenu::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const bool bBack = Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Android_Back;
	if (!bBack)
	{
		return FReply::Unhandled();
	}
	// The press that paused the match may still be held down.
	if (!Event.IsRepeat())
	{
		MenuSound::Play(EMenuSound::Back);
		OnResume.ExecuteIfBound();
	}
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
