#include "LoadingScreen.h"
#include "Engine/Texture2D.h"
#include "Rendering/DrawElements.h"

namespace
{
	// All in 1080p pixels.
	constexpr float BarWidth = 940.f;
	constexpr float BarHeight = 58.f;
	constexpr float BarBottom = 44.f;
	constexpr float SideGap = 60.f;
	constexpr float EdgeWidth = 6.f;
	constexpr float TrackWidth = 8.f;
	constexpr float LipHeight = 7.f;
	constexpr float ShadowDrop = 8.f;
	constexpr float FillInset = EdgeWidth + TrackWidth;
	constexpr float FillHeight = BarHeight - FillInset * 2.f;
	constexpr float FillRadius = FillHeight * 0.5f;
	constexpr float ShineHeight = 5.f;

	// The logo's colours, as on the menu's Play Now button.
	const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(0x00, 0x0E, 0x20));
	const FLinearColor Gold = FLinearColor::FromSRGBColor(FColor(0xFF, 0xDC, 0x1A));
	const FLinearColor Amber = FLinearColor::FromSRGBColor(FColor(0xFF, 0xA8, 0x00));
	const FLinearColor Orange = FLinearColor::FromSRGBColor(FColor(0xF8, 0x68, 0x00));
}

void SLoadingScreen::Construct(const FArguments& Args)
{
	Progress = Args._Progress;

	Picture.DrawAs = Args._Picture ? ESlateBrushDrawType::Image : ESlateBrushDrawType::NoDrawType;
	if (Args._Picture)
	{
		Picture.SetResourceObject(Args._Picture);
		Picture.ImageSize = FVector2f(Args._Picture->GetSizeX(), Args._Picture->GetSizeY());
	}
	Shadow = FSlateRoundedBoxBrush(Ink.CopyWithNewOpacity(0.4f), BarHeight * 0.5f);
	Edge = FSlateRoundedBoxBrush(FLinearColor::White, BarHeight * 0.5f);
	Track = FSlateRoundedBoxBrush(Ink, BarHeight * 0.5f - EdgeWidth);
	Lip = FSlateRoundedBoxBrush(Orange, FillRadius);
	Shine = FSlateRoundedBoxBrush(FLinearColor::White.CopyWithNewOpacity(0.45f), ShineHeight * 0.5f);
	SetCanTick(true);
}

void SLoadingScreen::Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime)
{
	if (IsInGameThread())
	{
		// The game thread only has time to draw this once it has finished loading.
		Bar.Reach(1.0, 1.0);
	}
	else if (Progress)
	{
		Bar.Reach(Progress->Reached, Progress->Next);
	}
	Bar.Advance(DeltaTime);
}

int32 SLoadingScreen::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const
{
	const FVector2f Window(Geometry.GetLocalSize());
	if (Window.X <= 0.f || Window.Y <= 0.f)
	{
		return Layer;
	}

	if (Picture.DrawAs != ESlateBrushDrawType::NoDrawType)
	{
		// Fills the window. Whatever sticks out is cut off evenly.
		const FVector2f Whole(Picture.ImageSize);
		const FVector2f Size = Whole * FMath::Max(Window.X / Whole.X, Window.Y / Whole.Y);
		FSlateDrawElement::MakeBox(Out, Layer++, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform((Window - Size) * 0.5f)), &Picture);
	}

	const float Scale = Window.Y / 1080.f;
	const FVector2f BarSize(FMath::Min(BarWidth, Window.X / Scale - SideGap * 2.f), BarHeight);
	const FVector2f BarAt((Window.X / Scale - BarSize.X) * 0.5f, 1080.f - BarBottom - BarHeight);
	const auto Area = [&](const FVector2f& At, const FVector2f& Size)
	{
		return Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Scale, (BarAt + At) * Scale));
	};
	const auto Box = [&](const FSlateBrush& Brush, const FVector2f& At, const FVector2f& Size)
	{
		FSlateDrawElement::MakeBox(Out, Layer++, Area(At, Size), &Brush, ESlateDrawEffect::None, Brush.GetTint(WidgetStyle));
	};

	Box(Shadow, FVector2f(0.f, ShadowDrop), BarSize);
	Box(Edge, FVector2f::ZeroVector, BarSize);
	Box(Track, FVector2f(EdgeWidth), BarSize - FVector2f(EdgeWidth * 2.f));

	// Never narrower than its own round ends.
	const FVector2f FillSize(FMath::Lerp(FillHeight, BarSize.X - FillInset * 2.f, static_cast<float>(Bar.GetShown())), FillHeight);
	const FVector2f FaceSize = FillSize - FVector2f(0.f, LipHeight);
	const float FaceRadius = FaceSize.Y * 0.5f;
	Box(Lip, FVector2f(FillInset), FillSize);
	FSlateDrawElement::MakeGradient(Out, Layer++, Area(FVector2f(FillInset), FaceSize),
		{FSlateGradientStop(FVector2f::ZeroVector, Gold), FSlateGradientStop(FaceSize, Amber)},
		Orient_Horizontal, ESlateDrawEffect::None, FVector4f(FaceRadius, FaceRadius, FaceRadius, FaceRadius));
	if (const float ShineWidth = FillSize.X - FillHeight; ShineWidth > ShineHeight)
	{
		Box(Shine, FVector2f(FillInset + FillRadius, FillInset + 4.f), FVector2f(ShineWidth, ShineHeight));
	}
	return Layer;
}
