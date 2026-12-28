#include "UI/UpdateScreen.h"
#include "UI/OnlineLook.h"
#include "UI/StickerButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	struct FUpdateSizes
	{
		float Width;
		float ButtonWidth;
		float ButtonHeight;
		float Gap;
		int32 TitleText;
		int32 NoteText;
		int32 ButtonText;
	};
	constexpr FUpdateSizes ForMouse = {760.f, 360.f, 100.f, 28.f, 46, 22, 36};
	constexpr FUpdateSizes ForThumbs = {1040.f, 520.f, 148.f, 36.f, 60, 32, 52};

	/** What OnlineLook::Question leaves for the content on either side. */
	constexpr float PanelEdge = 48.f;
}

void SUpdateScreen::Construct(const FArguments& Args)
{
	const FUpdateSizes& Sizes = Args._Thumbs ? ForThumbs : ForMouse;
	const FMargin Below(0.f, Sizes.Gap, 0.f, 0.f);
	OnExit = Args._OnExit;
	SetCursor(EMouseCursor::Default);
	SAssignNew(Button, SStickerButton).Label(LOCTEXT("Update", "Update")).Paint(OnlineLook::Gold).FontSize(Sizes.ButtonText).OnChosen(Args._OnUpdate);
	ChildSlot
	[
		OnlineLook::Question(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				OnlineLook::Words(LOCTEXT("TimeToUpdate", "Time to update!"), Sizes.TitleText)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(Below)
			[
				OnlineLook::Note(LOCTEXT("NewVersion", "There's a new version of Just Football. Get it on Google Play to keep playing."), Sizes.NoteText, Sizes.Width - PanelEdge * 2.f, ETextJustify::Center)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(Below)
			[
				SNew(SBox).WidthOverride(Sizes.ButtonWidth).HeightOverride(Sizes.ButtonHeight)[Button.ToSharedRef()]
			], Sizes.Width)
	];
}

FReply SUpdateScreen::OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event)
{
	return FReply::Handled().SetUserFocus(GetButton());
}

FReply SUpdateScreen::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return FReply::Handled();
}

FReply SUpdateScreen::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Android_Back && !Event.IsRepeat())
	{
		OnExit.ExecuteIfBound();
	}
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
