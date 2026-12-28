#include "UI/FullTime.h"
#include "UI/Bounce.h"
#include "UI/LockerWidgets.h"
#include "UI/MoodFace.h"
#include "UI/OnlineLook.h"
#include "UI/StickerPainter.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	struct FFullTimeSizes
	{
		float Rematch;
		float Other;
		float Height;
		int32 Text;
		int32 SmallText;
		int32 NoteText;

		/** The slip that asks for feedback. */
		float SlipWidth;
		float FaceHeight;
		float Face;
		int32 SlipText;
	};
	constexpr FFullTimeSizes ForMouse = {460.f, 390.f, 118.f, 42, 30, 20, 380.f, 92.f, 66.f, 22};
	constexpr FFullTimeSizes ForThumbs = {560.f, 480.f, 150.f, 54, 38, 24, 480.f, 124.f, 88.f, 28};

	constexpr float BelowButtons = 44.f;
	constexpr float Gap = 26.f;

	/** A slip of paper with something to know on it. */
	TSharedRef<SWidget> PaperSlip(const FText& Words, int32 Size)
	{
		static const FSlateRoundedBoxBrush Paper(LockerLook::Paper, 14.f, StickerLook::Ink, 5.f);
		return SNew(SBorder).BorderImage(&Paper).Padding(FMargin(17.f, 5.f, 16.f, 6.f)).HAlign(HAlign_Center)[OnlineLook::Words(Words, Size)];
	}
}

void SFullTime::Construct(const FArguments& Args)
{
	bWaiting = Args._Waiting;
	OnRematch = Args._OnRematch;
	OnPause = Args._OnPause;
	SetCursor(EMouseCursor::Default);

	const FFullTimeSizes& Sizes = Args._Thumbs ? ForThumbs : ForMouse;
	const auto Add = [this, &Sizes](EFullTimeButton Button, const FText& Label, const FStickerPaint& Paint, EMenuSound Sound, const FSimpleDelegate& OnChosen)
	{
		const bool bMain = Button == EFullTimeButton::Rematch;
		const TSharedRef<SWidget> Widget = SNew(SStickerButton).Label(Label).Paint(Paint).FontSize(bMain ? Sizes.Text : Sizes.SmallText).Sound(Sound).OnChosen(OnChosen);
		Buttons.Add(Button, Widget);
		return SNew(SBox).WidthOverride(bMain ? Sizes.Rematch : Sizes.Other).HeightOverride(Sizes.Height)[Widget];
	};

	const auto Unless = [Waiting = Args._Waiting](EVisibility Asked, EVisibility NotAsked)
	{
		return TAttribute<EVisibility>::CreateLambda([Waiting, Asked, NotAsked]() { return Waiting.Get() ? Asked : NotAsked; });
	};
	const TSharedRef<SOverlay> Rematch = SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SBox).Visibility(Unless(EVisibility::Hidden, EVisibility::SelfHitTestInvisible))
			[
				Add(EFullTimeButton::Rematch, Args._Tutorial ? LOCTEXT("PlayNow", "Play Now") : LOCTEXT("Rematch", "Rematch!"), HudLook::Gold, EMenuSound::Press, FSimpleDelegate::CreateSP(this, &SFullTime::AskAgain))
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			// In place of the button, once it has been pressed.
			SNew(SBox).Visibility(Unless(EVisibility::HitTestInvisible, EVisibility::Hidden)).MaxDesiredWidth(Sizes.Rematch)
			[
				SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
				[
					StickerLook::Lettering(FText::Format(LOCTEXT("WaitingRematch", "Waiting for {0}..."), Args._Rival), Sizes.SmallText, FLinearColor::White)
				]
			]
		];
	if (!Args._Thumbs && !Args._Tutorial)
	{
		Rematch->AddSlot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0.f, -8.f, -10.f, 0.f)
		[
			SNew(SBox).Visibility(Unless(EVisibility::Hidden, EVisibility::HitTestInvisible))
			[
				PaperSlip(LOCTEXT("KeyRematch", "R"), Sizes.NoteText)
			]
		];
	}

	const TSharedRef<SHorizontalBox> Choices = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[Rematch];
	const auto AddBeside = [&Choices](const TSharedRef<SWidget>& Button)
	{
		Choices->AddSlot().AutoWidth().Padding(Gap, 0.f, 0.f, 0.f)[Button];
	};
	if (Args._OnLobby.IsBound())
	{
		AddBeside(Add(EFullTimeButton::Lobby, LOCTEXT("ToLobby", "Back to Lobby"), HudLook::Green, EMenuSound::Back, Args._OnLobby));
	}
	AddBeside(Add(EFullTimeButton::Leave, Args._Online ? LOCTEXT("LeaveMatch", "Leave") : LOCTEXT("MainMenu", "Main Menu"), HudLook::PaintOf(EFootballTeam::Home), EMenuSound::Back, Args._OnLeave));

	const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox);
	if (Args._Online)
	{
		const TAttribute<bool> Ready = Args._RivalReady;
		const TAttribute<bool> Asked = Args._Waiting;
		Column->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 12.f)
		[
			SNew(SBox).Visibility_Lambda([Ready, Asked]() { return Ready.Get() && !Asked.Get() ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
			[
				PaperSlip(FText::Format(LOCTEXT("RivalRematch", "{0} wants a rematch!"), Args._Rival), Sizes.NoteText)
			]
		];
	}
	Column->AddSlot().AutoHeight().HAlign(HAlign_Center)[Choices];

	// As tall as the screen whatever its shape, like everything else that is drawn at full time.
	const TSharedRef<SOverlay> Screen = SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFitY)
			.HAlign(HAlign_Center)
			[
				SNew(SBox)
				.HeightOverride(static_cast<float>(FStickerPainter::Height))
				.VAlign(VAlign_Bottom)
				.Padding(0.f, 0.f, 0.f, BelowButtons)
				[
					SAssignNew(Row, SBox)[Column]
				]
			]
		];
	if (Args._AskFeedback)
	{
		Screen->AddSlot()[MakeSlip(Args)];
		Screen->AddSlot()
		[
			SAssignNew(Feedback, SFeedback)
			.Visibility_Lambda([this]() { return bAnswering ? EVisibility::Visible : EVisibility::Collapsed; })
			.Thumbs(Args._Thumbs)
			.OnSend(Args._OnFeedback)
			.OnClosed(this, &SFullTime::StopAnswering)
		];
	}
	ChildSlot[Screen];
	Row->SetRenderTransformPivot(FVector2D(0.5, 1.0));
	SetCanTick(true);
}

TSharedRef<SWidget> SFullTime::MakeSlip(const FArguments& Args)
{
	/** Clear of the camera hole on most phones, which is halfway down. */
	constexpr float FromEdge = 36.f;

	const FFullTimeSizes& Sizes = Args._Thumbs ? ForThumbs : ForMouse;
	return SNew(SScaleBox)
		.Visibility(EVisibility::SelfHitTestInvisible) // It covers the screen, and the buttons are behind it.
		.Stretch(EStretch::ScaleToFitY)
		.HAlign(HAlign_Right)
		[
			SNew(SBox)
			.HeightOverride(static_cast<float>(FStickerPainter::Height))
			.VAlign(VAlign_Top)
			.Padding(0.f, FromEdge, FromEdge, 0.f)
			[
				SAssignNew(Slip, SBox).WidthOverride(Sizes.SlipWidth)
				[
					LockerLook::Panel(LockerLook::Paper, FMargin(20.f, 14.f, 20.f, 18.f), SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[
							OnlineLook::Words(LOCTEXT("EnjoyingIt", "Enjoying the game?"), Sizes.SlipText)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
						[
							SAssignNew(Faces, SMoodPicker).FaceSize(Sizes.Face).Height(Sizes.FaceHeight).OnPicked(this, &SFullTime::Answer)
						])
				]
			]
		];
}

void SFullTime::Answer(EMood Mood)
{
	bAnswering = true;
	Feedback->Start(Mood);
}

void SFullTime::StopAnswering()
{
	// Asked and answered, whatever the answer was.
	bAnswering = false;
	Slip->SetVisibility(EVisibility::Collapsed);
	FSlateApplication::Get().SetKeyboardFocus(SharedThis(this));
}

void SFullTime::AskAgain()
{
	if (!bWaiting.Get())
	{
		OnRematch.ExecuteIfBound();
	}
}

void SFullTime::Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime)
{
	SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
	Age += DeltaTime;

	// Up from under the screen.
	constexpr double From = 320.0;
	Row->SetRenderTransform(FSlateRenderTransform(FVector2D(0.0, From * Bounce::Slam(Age))));
	if (Slip)
	{
		// Down from above it, a little later.
		constexpr double Delay = 0.7;
		Slip->SetRenderTransform(FSlateRenderTransform(FVector2D(0.0, Age < Delay ? -From : -From * Bounce::Slam(Age - Delay))));
	}
}

FReply SFullTime::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return FReply::Handled();
}

FReply SFullTime::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (Event.IsRepeat())
	{
		return FReply::Handled();
	}
	if (Key == EKeys::R || (Key == EKeys::Enter && HasKeyboardFocus()))
	{
		MenuSound::Play(EMenuSound::Press);
		AskAgain();
		return FReply::Handled();
	}
	if (Key == EKeys::Escape || Key == EKeys::Android_Back)
	{
		OnPause.ExecuteIfBound();
		return FReply::Handled();
	}
	if (HasKeyboardFocus() && (Key == EKeys::Left || Key == EKeys::Right || Key == EKeys::Tab))
	{
		// From nothing picked to the first of the buttons. After that Slate moves between them.
		return FReply::Handled().SetUserFocus(GetButton(EFullTimeButton::Rematch), EFocusCause::Navigation);
	}
	return FReply::Unhandled();
}

#undef LOCTEXT_NAMESPACE
