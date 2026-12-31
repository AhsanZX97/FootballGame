#include "UI/OnlineLook.h"
#include "Brushes/SlateColorBrush.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Text/STextBlock.h"

const FOnlineSizes& FOnlineSizes::For(bool bThumbs)
{
	static const FOnlineSizes Mouse;
	static const FOnlineSizes Thumbs = []()
	{
		FOnlineSizes Big;
		Big.VersusWidth = 1500.f;
		Big.LobbyWidth = 1200.f;
		Big.NameColumn = 520.f;
		Big.ListHeight = 344.f;
		Big.EntryHeight = 106.f;
		Big.FieldHeight = 88.f;
		Big.ButtonHeight = 132.f;
		Big.SmallButtonHeight = 122.f;
		Big.TitleText = 58;
		Big.ButtonText = 46;
		Big.SmallButtonText = 40;
		Big.HeadingText = 30;
		Big.FieldText = 28;
		Big.SmallText = 23;
		return Big;
	}();
	return bThumbs ? Thumbs : Mouse;
}

TSharedRef<SWidget> OnlineLook::Fit(const TSharedRef<SWidget>& Content)
{
	return SNew(SScaleBox)
		.Stretch(EStretch::ScaleToFit)
		[
			SNew(SBox).WidthOverride(1920.f).HeightOverride(1080.f).HAlign(HAlign_Center).VAlign(VAlign_Center)[Content]
		];
}

TSharedRef<STextBlock> OnlineLook::Words(const TAttribute<FText>& Text, int32 Size, const FLinearColor& Tint)
{
	return SNew(STextBlock).Text(Text).Font(LockerLook::Font(Size)).ColorAndOpacity(Tint);
}

TSharedRef<STextBlock> OnlineLook::Name(const TAttribute<FText>& Text, int32 Size, const TAttribute<FSlateColor>& Tint)
{
	return SNew(STextBlock).Text(Text).Font(LockerLook::Font(Size)).ColorAndOpacity(Tint).OverflowPolicy(ETextOverflowPolicy::Ellipsis);
}

TSharedRef<STextBlock> OnlineLook::Note(const TAttribute<FText>& Text, int32 Size, float Width, ETextJustify::Type Align)
{
	return SNew(STextBlock).Text(Text).Font(LockerLook::Font(Size)).ColorAndOpacity(StickerLook::Ink.CopyWithNewOpacity(0.7f)).WrapTextAt(Width).Justification(Align);
}

TSharedRef<SEditableTextBox> OnlineLook::Field(const FString& Text, const FText& Hint, int32 Longest, int32 FontSize, const FOnTextCommitted& OnTyped)
{
	return SNew(SEditableTextBox)
		.Style(&LockerLook::TextBox())
		.Font(LockerLook::Font(FontSize))
		.Text(FText::FromString(Text))
		.HintText(Hint)
		.MaximumLength(Longest)
		.SelectAllTextWhenFocused(true)
		.OnTextCommitted(OnTyped);
}

TSharedRef<SWidget> OnlineLook::Choice(const FText& Label, int32 FontSize, const TAttribute<bool>& bPicked, const FSimpleDelegate& OnChosen)
{
	FPlatePaint Paint;
	Paint.Picked = LockerLook::Blue;
	Paint.PickedEdge = LockerLook::DeepBlue;
	return SNew(SPlate)
		.Paint(Paint)
		.Picked(bPicked)
		.OnChosen(OnChosen)
		[
			SNew(STextBlock).Text(Label).Font(LockerLook::Font(FontSize)).ColorAndOpacity_Lambda([bPicked]() { return FSlateColor(bPicked.Get() ? FLinearColor::White : StickerLook::Ink); })
		];
}

TSharedRef<SWidget> OnlineLook::Sheet(const TSharedRef<SWidget>& Content, float Width)
{
	return SNew(SBox).WidthOverride(Width)[LockerLook::Panel(LockerLook::Paper, FMargin(36.f, 30.f), Content)];
}

TSharedRef<SWidget> OnlineLook::Question(const TSharedRef<SWidget>& Content, float Width)
{
	static const FSlateColorBrush Shade(StickerLook::Ink.CopyWithNewOpacity(0.6f));
	return SNew(SBorder)
		.BorderImage(&Shade)
		.Padding(0.f)
		[
			Fit(Sheet(Content, Width))
		];
}
