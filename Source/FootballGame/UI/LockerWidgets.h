#pragma once

#include "Brushes/SlateRoundedBoxBrush.h"
#include "CoreMinimal.h"
#include "UI/StickerButton.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

DECLARE_DELEGATE_OneParam(FOnDialMoved, float);
DECLARE_DELEGATE_TwoParams(FOnColourPicked, FColor, bool /*bFinished*/);

/** The colours of the locker, to go with the logo's. */
namespace LockerLook
{
	inline const FLinearColor Blue = StickerLook::Hex(0x1C82EC);
	inline const FLinearColor DeepBlue = StickerLook::Hex(0x0A5DBB);
	inline const FLinearColor Gold = StickerLook::Hex(0xFFC62B);
	inline const FLinearColor PaleGold = StickerLook::Hex(0xFFE9A8);
	inline const FLinearColor Paper = StickerLook::Hex(0xFFFDF6);
	inline const FLinearColor Sky = StickerLook::Hex(0xDDF0FF);

	FSlateFontInfo Font(int32 Size);
	const FEditableTextBoxStyle& TextBox();

	/** A big rounded panel with the sticker's white edge and navy outline. */
	TSharedRef<SWidget> Panel(const FLinearColor& Fill, const FMargin& Padding, const TSharedRef<SWidget>& Content);
}

/** How a plate looks normally, under the cursor, and picked. */
struct FPlatePaint
{
	FLinearColor Fill = LockerLook::Paper;
	FLinearColor Hovered = LockerLook::Sky;
	FLinearColor Picked = LockerLook::Paper;
	FLinearColor Edge = StickerLook::Ink.CopyWithNewOpacity(0.18f);
	FLinearColor PickedEdge = LockerLook::Blue;
	float Radius = 18.f;
	float EdgeWidth = 4.f;
};

/** A flat rounded button that can stay picked: tabs, cards, swatches and small actions. */
class SPlate : public SButton
{
public:
	SLATE_BEGIN_ARGS(SPlate)
		: _Picked(false)
		, _Padding(8.f)
	{
	}
		SLATE_ARGUMENT(FPlatePaint, Paint)
		SLATE_ATTRIBUTE(bool, Picked)
		SLATE_ARGUMENT(FMargin, Padding)
		SLATE_EVENT(FSimpleDelegate, OnChosen)
		SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override;
	virtual const FSlateBrush* GetFocusBrush() const override { return nullptr; }

private:
	FSlateRoundedBoxBrush Normal{FLinearColor::White, 0.f};
	FSlateRoundedBoxBrush Hovered{FLinearColor::White, 0.f};
	FSlateRoundedBoxBrush Chosen{FLinearColor::White, 0.f};
	TAttribute<bool> Picked;
};

/** A slider from 0 to 1. Fills up from the resting value, or shows a run of colours. */
class SDial : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SDial)
		: _Value(0.f)
		, _Rest(0.f)
	{
	}
		SLATE_ATTRIBUTE(float, Value)
		SLATE_ARGUMENT(float, Rest)
		SLATE_ATTRIBUTE(TArray<FLinearColor>, Colours)
		SLATE_EVENT(FOnDialMoved, OnMoved)

		/** Let go of, after any number of moves. */
		SLATE_EVENT(FSimpleDelegate, OnFinished)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float Scale) const override { return FVector2D(160.0, 34.0); }
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	void MoveTo(const FGeometry& Geometry, const FPointerEvent& Event);

	TAttribute<float> Value;
	float Rest = 0.f;
	TAttribute<TArray<FLinearColor>> Colours;
	FOnDialMoved OnMoved;
	FSimpleDelegate OnFinished;

	FSlateRoundedBoxBrush Track{FLinearColor::White, 0.f};
	FSlateRoundedBoxBrush Filled{FLinearColor::White, 0.f};
	FSlateRoundedBoxBrush Thumb{FLinearColor::White, 0.f};
	FSlateRoundedBoxBrush HeldThumb{FLinearColor::White, 0.f};
};

/** Swatches to pick from, sliders for anything in between, and the colour's code. */
class SColourPicker : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SColourPicker) {}
		SLATE_ATTRIBUTE(FColor, Colour)
		SLATE_ARGUMENT(TArray<FColor>, Swatches)
		SLATE_EVENT(FOnColourPicked, OnPicked)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

private:
	/** Hue, saturation and brightness, each 0..1. Greys keep the hue they were made with. */
	FVector3f Mix() const;
	void Remix(const FVector3f& NewMix);
	TSharedRef<SWidget> MakeSliders();

	TAttribute<FColor> Colour;
	FOnColourPicked OnPicked;
	mutable FVector3f LastMix = FVector3f::ZeroVector;
	mutable FColor LastColour = FColor::Transparent;
};
