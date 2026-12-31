#pragma once

#include "CoreMinimal.h"
#include "Framework/SlateDelegates.h"
#include "Framework/Text/TextLayout.h"
#include "UI/LockerWidgets.h"

class SEditableTextBox;
class STextBlock;

/** How big everything is on the screens for playing somebody else, in 1080p pixels. */
struct FOnlineSizes
{
	float VersusWidth = 1120.f;
	float LobbyWidth = 840.f;
	float NameColumn = 400.f;
	float ListHeight = 292.f;
	float EntryHeight = 82.f;
	float FieldHeight = 54.f;
	float ButtonHeight = 104.f;
	float SmallButtonHeight = 84.f;
	float Gap = 16.f;
	int32 TitleText = 62;
	int32 ButtonText = 36;
	int32 SmallButtonText = 28;
	int32 HeadingText = 21;
	int32 FieldText = 18;
	int32 SmallText = 15;

	static const FOnlineSizes& For(bool bThumbs);
};

/** What the screens for playing somebody else are made of, in the style of the locker. */
namespace OnlineLook
{
	inline const FStickerPaint Gold = {StickerLook::Hex(0xFFDC1A), StickerLook::Hex(0xFFA800), StickerLook::Hex(0xF86800)};
	inline const FStickerPaint Blue = {StickerLook::Hex(0x2BA6FF), StickerLook::Hex(0x0A78DC), StickerLook::Hex(0x0A4E9E)};

	/** Laid out on a 1080p screen and scaled to fit the window. */
	TSharedRef<SWidget> Fit(const TSharedRef<SWidget>& Content);
	TSharedRef<STextBlock> Words(const TAttribute<FText>& Text, int32 Size, const FLinearColor& Tint = StickerLook::Ink);

	/** Something somebody has called themselves or their lobby, which is cut short if there is no room. */
	TSharedRef<STextBlock> Name(const TAttribute<FText>& Text, int32 Size, const TAttribute<FSlateColor>& Tint = FSlateColor(StickerLook::Ink));

	/** Fainter, and as many lines as it takes. */
	TSharedRef<STextBlock> Note(const TAttribute<FText>& Text, int32 Size, float Width, ETextJustify::Type Align = ETextJustify::Left);
	TSharedRef<SEditableTextBox> Field(const FString& Text, const FText& Hint, int32 Longest, int32 FontSize, const FOnTextCommitted& OnTyped);

	/** A flat button that stays picked. */
	TSharedRef<SWidget> Choice(const FText& Label, int32 FontSize, const TAttribute<bool>& bPicked, const FSimpleDelegate& OnChosen);

	/** A panel this wide with something to fill in on it. */
	TSharedRef<SWidget> Sheet(const TSharedRef<SWidget>& Content, float Width);

	/** Darkens the whole screen, with a question on a sheet in the middle. */
	TSharedRef<SWidget> Question(const TSharedRef<SWidget>& Content, float Width);
}
