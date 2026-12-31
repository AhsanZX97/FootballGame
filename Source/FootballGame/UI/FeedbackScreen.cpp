#include "UI/FeedbackScreen.h"
#include "Framework/Application/SlateApplication.h"
#include "UI/MoodFace.h"
#include "UI/OnlineLook.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "JustFootball"

struct FFeedbackSizes
{
	float Width;
	float FaceHeight;
	float Face;
	float CommentHeight;
	float ButtonHeight;
	float Gap;
	int32 TitleText;
	int32 CommentText;
	int32 NoteText;
	int32 ButtonText;
};

namespace
{
	constexpr FFeedbackSizes ForMouse = {760.f, 132.f, 92.f, 132.f, 100.f, 18.f, 46, 20, 15, 32};
	constexpr FFeedbackSizes ForThumbs = {1120.f, 176.f, 124.f, 168.f, 132.f, 20.f, 56, 28, 23, 44};

	/** What OnlineLook::Sheet leaves for the content on either side. */
	constexpr float PanelEdge = 48.f;
}

void SFeedback::Construct(const FArguments& Args)
{
	const FFeedbackSizes& Sizes = Args._Thumbs ? ForThumbs : ForMouse;
	OnSend = Args._OnSend;
	OnClosed = Args._OnClosed;
	SetCursor(EMouseCursor::Default);
	const TSharedRef<SWidget> Content = SAssignNew(Pages, SWidgetSwitcher)
		+ SWidgetSwitcher::Slot()[MakeQuestions(Sizes)]
		+ SWidgetSwitcher::Slot().VAlign(VAlign_Center)[MakeThanks(Sizes)];
	ChildSlot
	[
		Args._Bare ? OnlineLook::Sheet(Content, Sizes.Width) : OnlineLook::Question(Content, Sizes.Width)
	];
}

TSharedRef<SWidget> SFeedback::MakeQuestions(const FFeedbackSizes& Sizes)
{
	const auto Add = [this, &Sizes](EFeedbackButton Button, const FText& Label, const FStickerPaint& Paint, EMenuSound Sound, const FSimpleDelegate& OnChosen)
	{
		const TSharedRef<SWidget> Widget = SNew(SStickerButton).Label(Label).Paint(Paint).FontSize(Sizes.ButtonText).Sound(Sound).OnChosen(OnChosen);
		Buttons.Add(Button, Widget);
		return SNew(SBox).HeightOverride(Sizes.ButtonHeight)[Widget];
	};
	const FMargin Below(0.f, Sizes.Gap, 0.f, 0.f);
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			OnlineLook::Words(LOCTEXT("HowIsTheGame", "How's the game?"), Sizes.TitleText)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(Below)
		[
			SAssignNew(Faces, SMoodPicker)
			.FaceSize(Sizes.Face)
			.Height(Sizes.FaceHeight)
			.Gap(Sizes.Gap)
			.Picked_Lambda([this]() { return Mood; })
			.OnPicked_Lambda([this](EMood Picked) { Mood = Picked; })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(Below)
		[
			SNew(SBox).HeightOverride(Sizes.CommentHeight)
			[
				SAssignNew(Comment, SMultiLineEditableTextBox)
				.Style(&LockerLook::TextBox())
				.Font(LockerLook::Font(Sizes.CommentText))
				.HintText(LOCTEXT("WhatToFix", "What should we fix or add? (if you like)"))
				.MaximumLength(Feedback::Longest)
				.AutoWrapText(true)
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(Below)
		[
			OnlineLook::Note(LOCTEXT("WhatIsSent", "We also get the game's version, your device's model and how many matches you've played. Nothing about who you are."), Sizes.NoteText, Sizes.Width - PanelEdge * 2.f)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(Below)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				Add(EFeedbackButton::Cancel, LOCTEXT("NotNow", "Not Now"), OnlineLook::Blue, EMenuSound::Back, OnClosed)
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(Sizes.Gap, 0.f, 0.f, 0.f)
			[
				// Not before there is something to send.
				SNew(SBox).Visibility_Lambda([this]() { return Mood ? EVisibility::SelfHitTestInvisible : EVisibility::Hidden; })
				[
					Add(EFeedbackButton::Send, LOCTEXT("Send", "Send"), OnlineLook::Gold, EMenuSound::Press, FSimpleDelegate::CreateSP(this, &SFeedback::Send))
				]
			]
		];
}

TSharedRef<SWidget> SFeedback::MakeThanks(const FFeedbackSizes& Sizes)
{
	const TSharedRef<SWidget> Done = SNew(SStickerButton).Label(LOCTEXT("Done", "Done")).Paint(OnlineLook::Gold).FontSize(Sizes.ButtonText).Sound(EMenuSound::Back).OnChosen(OnClosed);
	Buttons.Add(EFeedbackButton::Done, Done);
	const FMargin Below(0.f, Sizes.Gap * 1.5f, 0.f, 0.f);
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SNew(SMoodFace).Mood(EMood::Great).Size(Sizes.Face * 1.4f)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(Below)
		[
			OnlineLook::Words(LOCTEXT("Thanks", "Thank you!"), Sizes.TitleText)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(Below)
		[
			OnlineLook::Note(LOCTEXT("ItHelps", "It really helps to make the game better."), Sizes.CommentText, Sizes.Width - PanelEdge * 2.f, ETextJustify::Center)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(Below)
		[
			SNew(SBox).WidthOverride(Sizes.Width * 0.45f).HeightOverride(Sizes.ButtonHeight)[Done]
		];
}

void SFeedback::Start(const TOptional<EMood>& NewMood)
{
	Mood = NewMood;
	bSent = false;
	Comment->SetText(FText::GetEmpty());
	Pages->SetActiveWidgetIndex(0);

	// Not the comment, which would bring up a phone's keyboard before anybody wants it.
	FSlateApplication::Get().SetKeyboardFocus(SharedThis(this));
}

TSharedRef<SWidget> SFeedback::GetFace(EMood Which) const
{
	return Faces->GetButton(Which);
}

void SFeedback::SetComment(const FString& Text)
{
	Comment->SetText(FText::FromString(Text));
}

void SFeedback::Send()
{
	if (!Mood || bSent)
	{
		return;
	}
	bSent = true;
	OnSend.ExecuteIfBound(*Mood, Comment->GetText().ToString());
	Pages->SetActiveWidgetIndex(1);
	FSlateApplication::Get().SetKeyboardFocus(GetButton(EFeedbackButton::Done));
}

FReply SFeedback::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return FReply::Handled();
}

FReply SFeedback::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Android_Back)
	{
		if (!Event.IsRepeat())
		{
			MenuSound::Play(EMenuSound::Back);
			OnClosed.ExecuteIfBound();
		}
		return FReply::Handled();
	}
	const FReply Moved = SCompoundWidget::OnKeyDown(Geometry, Event);
	return Moved.IsEventHandled() ? Moved : FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
