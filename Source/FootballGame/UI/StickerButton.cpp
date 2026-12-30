#include "UI/StickerButton.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/ArrangedChildren.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	// All in 1080p pixels.
	constexpr float CornerRadius = 34.f;
	constexpr float EdgeWidth = 6.f;
	constexpr float OutlineWidth = 9.f;
	constexpr float LipHeight = 11.f;
	constexpr float ShadowDrop = 9.f;
	constexpr float FaceInset = EdgeWidth + OutlineWidth;
	constexpr float FaceRadius = CornerRadius - FaceInset;
}

const FButtonStyle& StickerLook::BlankStyle()
{
	static const FButtonStyle Style = FButtonStyle()
		.SetNormal(FSlateNoResource())
		.SetHovered(FSlateNoResource())
		.SetPressed(FSlateNoResource())
		.SetDisabled(FSlateNoResource())
		.SetNormalPadding(FMargin(0.f))
		.SetPressedPadding(FMargin(0.f));
	return Style;
}

TSharedRef<SWidget> StickerLook::Lettering(const TAttribute<FText>& Text, int32 Size, const FLinearColor& Colour, const FLinearColor& Outline)
{
	/** Thickening each letter with an outline of its own colour rounds its corners off, like the lettering in the logo. */
	const int32 Rounding = FMath::Max(1, Size / 14);
	const int32 InkWidth = Rounding + Size / 7;

	const auto Layer = [&Text, Size](const FLinearColor& Tint, int32 Width)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", Size, FFontOutlineSettings(Width, Tint));
		Font.LetterSpacing = 130;
		return SNew(STextBlock).Text(Text).Font(Font).ColorAndOpacity(Tint);
	};
	return SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Layer(Outline, InkWidth)]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Layer(Colour, Rounding)];
}

void SStickerButton::Construct(const FArguments& Args)
{
	Paint = Args._Paint;
	Shadow = FSlateRoundedBoxBrush(StickerLook::Ink.CopyWithNewOpacity(0.4f), CornerRadius);
	Edge = FSlateRoundedBoxBrush(FLinearColor::White, CornerRadius);
	Outline = FSlateRoundedBoxBrush(StickerLook::Ink, CornerRadius - EdgeWidth);
	Lip = FSlateRoundedBoxBrush(Paint.Lip, FaceRadius);
	Shine = FSlateRoundedBoxBrush(FLinearColor::White.CopyWithNewOpacity(0.4f), 4.f);

	const FSimpleDelegate Chosen = Args._OnChosen;
	SButton::Construct(SButton::FArguments()
		.ButtonStyle(&StickerLook::BlankStyle())
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.ContentPadding(FMargin(0.f, 0.f, 0.f, LipHeight * 0.5f)) // Slate centres content, then moves it by the whole padding.
		.OnClicked_Lambda([Chosen, Sound = Args._Sound]()
		{
			MenuSound::Play(Sound);
			Chosen.ExecuteIfBound();
			return FReply::Handled();
		})
		[
			SAssignNew(Label, SOverlay)
			+ SOverlay::Slot()[StickerLook::Lettering(Args._Label, Args._FontSize, Paint.Label, Paint.LabelOutline)]
		]);

	SetCanTick(true);
	SetRenderTransformPivot(FVector2D(0.5, 0.5));
}

void SStickerButton::Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime)
{
	constexpr float PickRate = 16.f;
	constexpr float PushRate = 40.f;
	constexpr float PickedGrowth = 0.06f;

	SButton::Tick(Geometry, CurrentTime, DeltaTime);
	Picked = FMath::FInterpTo(Picked, IsEnabled() && HasKeyboardFocus() ? 1.f : 0.f, DeltaTime, PickRate);
	Pushed = FMath::FInterpTo(Pushed, IsPressed() ? 1.f : 0.f, DeltaTime, PushRate);
	SetRenderTransform(FSlateRenderTransform(1.f + PickedGrowth * Picked));
	Label->SetRenderTransform(FSlateRenderTransform(FVector2D(0.0, LipHeight * Pushed)));
}

int32 SStickerButton::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const
{
	constexpr float ShineHeight = 8.f;
	constexpr float ShineGap = 6.f;

	const FVector2f Size(Geometry.GetLocalSize());
	const auto Area = [&Geometry](const FVector2f& At, const FVector2f& Extent)
	{
		return Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(At));
	};
	const auto Box = [&](const FSlateBrush& Brush, const FVector2f& At, const FVector2f& Extent)
	{
		FSlateDrawElement::MakeBox(Out, Layer++, Area(At, Extent), &Brush, ESlateDrawEffect::None, Brush.GetTint(WidgetStyle));
	};

	Box(Shadow, FVector2f(0.f, ShadowDrop), Size);
	Box(Edge, FVector2f::ZeroVector, Size);
	Box(Outline, FVector2f(EdgeWidth), Size - FVector2f(EdgeWidth * 2.f));
	Box(Lip, FVector2f(FaceInset), Size - FVector2f(FaceInset * 2.f));

	const FVector2f FaceAt(FaceInset, FaceInset + LipHeight * Pushed);
	const FVector2f FaceSize = Size - FVector2f(FaceInset * 2.f, FaceInset * 2.f + LipHeight);
	FSlateDrawElement::MakeGradient(Out, Layer++, Area(FaceAt, FaceSize),
		{FSlateGradientStop(FVector2f::ZeroVector, Paint.Top), FSlateGradientStop(FaceSize, Paint.Bottom)},
		Orient_Horizontal, ESlateDrawEffect::None, FVector4f(FaceRadius, FaceRadius, FaceRadius, FaceRadius));
	Box(Shine, FaceAt + FVector2f(FaceRadius, ShineGap), FVector2f(FaceSize.X - FaceRadius * 2.f, ShineHeight));

	// Always painted as if enabled. Slate's own disabled effect turns the label to mud, and a greyed-out button has its own paint.
	FArrangedChildren Children(EVisibility::Visible);
	ArrangeChildren(Geometry, Children);
	for (int32 Index = 0; Index < Children.Num(); ++Index)
	{
		Layer = Children[Index].Widget->Paint(Args.WithNewParent(this), Children[Index].Geometry, Culling, Out, Layer, WidgetStyle, true);
	}
	return Layer;
}

void SStickerButton::OnMouseEnter(const FGeometry& Geometry, const FPointerEvent& Event)
{
	SButton::OnMouseEnter(Geometry, Event);
	if (IsEnabled())
	{
		// A finger only arrives on a button as it presses it, which makes a sound of its own.
		FSlateApplication::Get().SetKeyboardFocus(SharedThis(this), Event.IsTouchEvent() ? EFocusCause::SetDirectly : EFocusCause::Mouse);
	}
}

FReply SStickerButton::OnFocusReceived(const FGeometry& Geometry, const FFocusEvent& Event)
{
	// Not when a screen picks a button for itself as it opens.
	if (Event.GetCause() == EFocusCause::Mouse || Event.GetCause() == EFocusCause::Navigation)
	{
		MenuSound::Play(EMenuSound::Pick);
	}
	return SButton::OnFocusReceived(Geometry, Event);
}
