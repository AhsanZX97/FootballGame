#pragma once

#include "Audio/MenuSound.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "CoreMinimal.h"
#include "Widgets/Input/SButton.h"

/** Colours picked out of the logo, so that everything on the menu belongs with it. */
namespace StickerLook
{
	inline FLinearColor Hex(uint32 Rgb)
	{
		return FLinearColor::FromSRGBColor(FColor(Rgb >> 16 & 0xFF, Rgb >> 8 & 0xFF, Rgb & 0xFF));
	}

	/** The near-black navy that everything in the logo is outlined with. */
	inline const FLinearColor Ink = Hex(0x000E20);

	/** Fat outlined lettering, like the logo's. */
	TSharedRef<SWidget> Lettering(const TAttribute<FText>& Text, int32 Size, const FLinearColor& Colour, const FLinearColor& Outline = Ink);

	/** For buttons that do all their own drawing. */
	const FButtonStyle& BlankStyle();
}

/** The colours of one button. */
struct FStickerPaint
{
	FLinearColor Top = FLinearColor::White;
	FLinearColor Bottom = FLinearColor::White;

	/** The edge that shows below the face, until the button is pushed down. */
	FLinearColor Lip = FLinearColor::Gray;
	FLinearColor Label = FLinearColor::White;
	FLinearColor LabelOutline = StickerLook::Ink;
};

/** A chunky button drawn like the logo: white sticker edge, navy outline, glossy face. Hovering it also picks it for the keyboard. */
class SStickerButton : public SButton
{
public:
	SLATE_BEGIN_ARGS(SStickerButton)
		: _FontSize(40)
		, _Sound(EMenuSound::Press)
	{
	}
		SLATE_ATTRIBUTE(FText, Label)
		SLATE_ARGUMENT(FStickerPaint, Paint)
		SLATE_ARGUMENT(int32, FontSize)

		/** Heard when it is pressed. */
		SLATE_ARGUMENT(EMenuSound, Sound)
		SLATE_EVENT(FSimpleDelegate, OnChosen)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override;
	virtual void OnMouseEnter(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event) override;
	virtual const FSlateBrush* GetFocusBrush() const override { return nullptr; }

private:
	FStickerPaint Paint;
	TSharedPtr<SWidget> Label;

	FSlateRoundedBoxBrush Shadow{FLinearColor::Black, 0.f};
	FSlateRoundedBoxBrush Edge{FLinearColor::White, 0.f};
	FSlateRoundedBoxBrush Outline{FLinearColor::White, 0.f};
	FSlateRoundedBoxBrush Lip{FLinearColor::White, 0.f};
	FSlateRoundedBoxBrush Shine{FLinearColor::White, 0.f};

	/** Both 0..1, easing toward what the button is doing. */
	float Picked = 0.f;
	float Pushed = 0.f;
};
