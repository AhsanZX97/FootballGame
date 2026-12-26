#include "UI/StickerPainter.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/Geometry.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "UI/Bounce.h"

namespace
{
	/** The outline is this much wider than the white edge round it. */
	constexpr double InkRatio = 1.3;

	constexpr int32 LetterSpacing = 130;
	constexpr int32 PrintSpacing = 20;

	/** The same proportions as StickerLook::Lettering. */
	int32 RoundingOf(int32 Size)
	{
		return FMath::Max(1, Size / 14);
	}

	int32 InkOf(int32 Size)
	{
		return RoundingOf(Size) + Size / 7;
	}

	FSlateFontInfo MakeFont(int32 Size, int32 Outline, const FLinearColor& Colour, int32 Spacing)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", Size, FFontOutlineSettings(Outline, Colour));
		Font.LetterSpacing = Spacing;
		return Font;
	}

	FVector2D Measure(const FString& Text, const FSlateFontInfo& Font)
	{
		return FVector2D(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font));
	}

	FVector2D Along(double Degrees)
	{
		const double Angle = FMath::DegreesToRadians(Degrees);
		return FVector2D(FMath::Sin(Angle), -FMath::Cos(Angle));
	}

	TArray<FVector2D> MakeBurst(const FVector2D& Centre, double Outside, double Inside, int32 Spikes, double Turn)
	{
		TArray<FVector2D> Corners;
		for (int32 Index = 0; Index < Spikes * 2; ++Index)
		{
			// Uneven spikes look drawn by hand.
			const double Reach = Index % 2 ? Inside : Outside * (Index % 4 ? 0.9 : 1.0);
			Corners.Add(Centre + Along(Turn + 180.0 * Index / Spikes) * Reach);
		}
		return Corners;
	}
}

const FStickerPaint& HudLook::PaintOf(EFootballTeam Team)
{
	static const FStickerPaint Blue = {StickerLook::Hex(0x2BA6FF), StickerLook::Hex(0x0A78DC), StickerLook::Hex(0x0A4E9E)};
	return Team == EFootballTeam::Home ? Blue : Red;
}

FStickerPaint HudLook::PaintOf(const FLinearColor& Colour)
{
	const FLinearColor Solid = Colour.CopyWithNewOpacity(1.f);
	return {FMath::Lerp(Solid, FLinearColor::White, 0.22f), FMath::Lerp(Solid, FLinearColor::Black, 0.12f).CopyWithNewOpacity(1.f), FMath::Lerp(Solid, FLinearColor::Black, 0.6f).CopyWithNewOpacity(1.f)};
}

struct FStickerPainter::FMesh
{
	TArray<FSlateVertex> Corners;
	TArray<SlateIndex> Triangles;

	SlateIndex Add(const FStickerPainter& Painter, const FVector2D& At, const FLinearColor& Colour)
	{
		// What Slate does to the colours of everything else on its way to the screen.
		constexpr bool bSrgb = true;
		Corners.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Painter.Here, FVector2f(At), FVector2f(0.5f, 0.5f), Painter.Dim(Colour).ToFColor(bSrgb)));
		return static_cast<SlateIndex>(Corners.Num() - 1);
	}

	void Join(SlateIndex A, SlateIndex B, SlateIndex C)
	{
		Triangles.Append({A, B, C});
	}

	void JoinFour(SlateIndex A, SlateIndex B, SlateIndex C, SlateIndex D)
	{
		Join(A, B, C);
		Join(A, C, D);
	}
};

FStickerPainter::FStickerPainter(const FGeometry& Area, FSlateWindowElementList& InOut, int32 InLayer, const UTexture2D* InIcons, const UTexture2D* InCoin)
	: Out(InOut)
	, Icons(InIcons)
	, CoinPicture(InCoin)
	, Layer(InLayer)
{
	const FVector2D Size(Area.GetLocalSize());
	const double Scale = FMath::Max(0.01, Size.Y / Height);
	Width = Size.X / Scale;
	const FGeometry Screen = Area.MakeChild(FVector2f(Width, Height), FSlateLayoutTransform(static_cast<float>(Scale)));
	Fit = Screen.GetAccumulatedLayoutTransform();
	Here = Screen.GetAccumulatedRenderTransform();
}

FStickerPainter::FHold::FHold(FStickerPainter& InPainter, const FVector2D& Pivot, double Turn, const FVector2D& Stretch, double InAlpha)
	: Painter(InPainter)
	, Transform(InPainter.Here)
	, Alpha(InPainter.Alpha)
	, bHeld(InPainter.bTurned)
{
	const FVector2f Point(Pivot);
	const FMatrix2x2 Pose = Concatenate(FMatrix2x2(FScale2f(FVector2f(Stretch))), FMatrix2x2(FQuat2f(FMath::DegreesToRadians(static_cast<float>(Turn)))));
	Painter.Here = Concatenate(Concatenate(FSlateRenderTransform(-Point), Concatenate(FSlateRenderTransform(Pose), FSlateRenderTransform(Point))), Painter.Here);
	Painter.Alpha *= InAlpha;
	Painter.bTurned |= Turn != 0.0 || !Stretch.Equals(FVector2D::UnitVector);
}

FStickerPainter::FHold::~FHold()
{
	Painter.Here = Transform;
	Painter.Alpha = Alpha;
	Painter.bTurned = bHeld;
}

FPaintGeometry FStickerPainter::Place(const FVector2D& At, const FVector2D& Size) const
{
	const FSlateLayoutTransform Offset{FVector2f(At)};
	return FPaintGeometry(Concatenate(Offset, Fit), Concatenate(Offset, Here), FVector2f(Size), bTurned);
}

void FStickerPainter::Box(const FVector2D& At, const FVector2D& Size, const FLinearColor& Colour, double Radius)
{
	if (Size.X > 0.0 && Size.Y > 0.0)
	{
		const double Corner = FMath::Min3(Radius, Size.X * 0.5, Size.Y * 0.5);
		const FSlateRoundedBoxBrush Brush(FLinearColor::White, static_cast<float>(Corner));
		FSlateDrawElement::MakeBox(Out, Layer++, Place(At, Size), &Brush, ESlateDrawEffect::None, Dim(Colour));
	}
}

void FStickerPainter::Gradient(const FVector2D& At, const FVector2D& Size, const FLinearColor& Top, const FLinearColor& Bottom, double Radius)
{
	if (Size.X > 0.0 && Size.Y > 0.0)
	{
		const float Corner = static_cast<float>(FMath::Min3(Radius, Size.X * 0.5, Size.Y * 0.5));
		FSlateDrawElement::MakeGradient(Out, Layer++, Place(At, Size),
			{FSlateGradientStop(FVector2f::ZeroVector, Dim(Top)), FSlateGradientStop(FVector2f(Size), Dim(Bottom))},
			Orient_Horizontal, ESlateDrawEffect::None, FVector4f(Corner, Corner, Corner, Corner));
	}
}

double FStickerPainter::Card(const FVector2D& At, const FVector2D& Size, const FLinearColor& Fill, double Radius, double Edge)
{
	const double Inset = Edge * (1.0 + InkRatio);
	Box(At + FVector2D(0.0, Edge * 1.5), Size, StickerLook::Ink.CopyWithNewOpacity(0.35f), Radius);
	Box(At, Size, FLinearColor::White, Radius);
	Box(At + FVector2D(Edge), Size - FVector2D(Edge * 2.0), StickerLook::Ink, Radius - Edge);
	Box(At + FVector2D(Inset), Size - FVector2D(Inset * 2.0), Fill, Radius - Inset);
	return Inset;
}

void FStickerPainter::Plate(const FVector2D& At, const FVector2D& Size, const FStickerPaint& Paint, double Radius, double Edge)
{
	const double Lip = Edge * 1.6;
	const double Inset = Card(At, Size, Paint.Lip, Radius, Edge);
	const FVector2D Face = Size - FVector2D(Inset * 2.0, Inset * 2.0 + Lip);
	Gradient(At + FVector2D(Inset), Face, Paint.Top, Paint.Bottom, Radius - Inset);

	const double Margin = FMath::Max(Edge * 2.0, Radius - Inset);
	Box(At + FVector2D(Inset + Margin, Inset + Edge * 0.9), FVector2D(Face.X - Margin * 2.0, Edge * 1.1), FLinearColor::White.CopyWithNewOpacity(0.4f), Edge);
}

void FStickerPainter::Type(const FString& Text, const FSlateFontInfo& Font, const FVector2D& Middle, const FLinearColor& Colour, EAlign Align)
{
	if (Text.IsEmpty())
	{
		return;
	}
	const FVector2D Size = Measure(Text, Font);
	const double Left = Align == EAlign::Left ? 0.0 : Align == EAlign::Centre ? Size.X * 0.5 : Size.X;
	FSlateDrawElement::MakeText(Out, Layer, Place(Middle - FVector2D(Left, Size.Y * 0.5), Size), Text, Font, ESlateDrawEffect::None, Dim(Colour));
}

void FStickerPainter::Words(const FText& Text, const FVector2D& At, int32 Size, const FLinearColor& Colour, EAlign Align)
{
	// An outline and then the letters inside it, which Slate puts on a layer each.
	constexpr int32 LayersOfText = 2;
	const double Overhang = Align == EAlign::Centre ? 0.0 : (InkOf(Size) - RoundingOf(Size)) * (Align == EAlign::Left ? 1.0 : -1.0);
	Type(Text.ToString(), MakeFont(Size, InkOf(Size), Dim(StickerLook::Ink), LetterSpacing), At, StickerLook::Ink, Align);
	Layer += LayersOfText;
	Type(Text.ToString(), MakeFont(Size, RoundingOf(Size), Dim(Colour), LetterSpacing), At + FVector2D(Overhang, 0.0), Colour, Align);
	Layer += LayersOfText;
}

void FStickerPainter::Print(const FText& Text, const FVector2D& At, int32 Size, const FLinearColor& Colour, EAlign Align)
{
	Type(Text.ToString(), MakeFont(Size, 0, Colour, PrintSpacing), At, Colour, Align);
	++Layer;
}

void FStickerPainter::Headline(const FText& Text, const FVector2D& Centre, int32 Size, const FStickerPaint& Paint, TFunctionRef<FLetter(int32 Index)> Pose)
{
	const FString Letters = Text.ToString();
	const FSlateFontInfo Plain = MakeFont(Size, 0, FLinearColor::White, LetterSpacing);
	const double Whole = Measure(Letters, Plain).X;

	struct FSpot
	{
		FVector2D At;
		FLetter Pose;
	};
	TArray<FSpot> Spots;
	double Before = 0.0;
	for (int32 Index = 0; Index < Letters.Len(); ++Index)
	{
		const double After = Measure(Letters.Left(Index + 1), Plain).X;
		Spots.Add({Centre + FVector2D((Before + After - Whole) * 0.5, 0.0), Pose(Index)});
		Before = After;
	}

	// One layer of every letter at a time, so that no letter's edge covers its neighbour's face.
	const auto Pass = [&](int32 Outline, const FLinearColor& Colour, const FVector2D& Shift)
	{
		constexpr int32 LayersOfText = 2;
		const FSlateFontInfo Font = MakeFont(Size, Outline, Dim(Colour), LetterSpacing);
		for (int32 Index = 0; Index < Spots.Num(); ++Index)
		{
			const FLetter& Letter = Spots[Index].Pose;
			if (!FChar::IsWhitespace(Letters[Index]) && !Letter.Stretch.IsNearlyZero())
			{
				const FVector2D At = Spots[Index].At + Letter.Offset;
				const FHold Hold(*this, At, Letter.Turn, Letter.Stretch);
				Type(Letters.Mid(Index, 1), Font, At + Shift, Colour, EAlign::Centre);
			}
		}
		Layer += LayersOfText;
	};
	const double Lip = Size * 0.07;
	const int32 Ink = InkOf(Size);
	Pass(Ink + FMath::Max(3, Size / 12), FLinearColor::White, FVector2D(0.0, Lip * 0.6));
	Pass(Ink, StickerLook::Ink, FVector2D(0.0, Lip));
	Pass(Ink, StickerLook::Ink, FVector2D::ZeroVector);
	Pass(RoundingOf(Size), Paint.Lip, FVector2D(0.0, Lip));
	Pass(RoundingOf(Size), Paint.Top, FVector2D::ZeroVector);
}

double FStickerPainter::WidthOf(const FText& Text, int32 Size)
{
	return Measure(Text.ToString(), MakeFont(Size, InkOf(Size), FLinearColor::White, LetterSpacing)).X;
}

double FStickerPainter::WidthOfPrint(const FText& Text, int32 Size)
{
	return Measure(Text.ToString(), MakeFont(Size, 0, FLinearColor::White, PrintSpacing)).X;
}

int32 FStickerPainter::SizeToFit(const FText& Text, int32 Size, double Widest)
{
	constexpr int32 Smallest = 6;
	const double Natural = WidthOf(Text, Size);
	return Natural > Widest ? FMath::Max(Smallest, FMath::FloorToInt32(Size * Widest / Natural)) : Size;
}

void FStickerPainter::Draw(const FMesh& Mesh)
{
	if (Mesh.Triangles.Num() > 0)
	{
		// Without a texture it is plain white, so what shows is the colours of the corners.
		FSlateDrawElement::MakeCustomVerts(Out, Layer++, FSlateResourceHandle(), Mesh.Corners, Mesh.Triangles, nullptr, 0, 0);
	}
}

void FStickerPainter::Shape(TConstArrayView<FVector2D> Corners, const FLinearColor& Top, const FLinearColor& Bottom)
{
	FBox2D Bounds(ForceInit);
	FVector2D Middle = FVector2D::ZeroVector;
	for (const FVector2D& Corner : Corners)
	{
		Bounds += Corner;
		Middle += Corner / Corners.Num();
	}
	const auto ColourAt = [&](const FVector2D& At)
	{
		return FMath::Lerp(Top, Bottom, static_cast<float>((At.Y - Bounds.Min.Y) / FMath::Max(1.0, Bounds.GetSize().Y)));
	};

	// A strip round the outside that fades to nothing over about a pixel keeps the edges smooth.
	const double Soft = 1.2 / Fit.GetScale();
	FMesh Mesh;
	const SlateIndex Hub = Mesh.Add(*this, Middle, ColourAt(Middle));
	for (const FVector2D& Corner : Corners)
	{
		const FVector2D Outward = (Corner - Middle).GetSafeNormal() * Soft;
		Mesh.Add(*this, Corner - Outward * 0.5, ColourAt(Corner));
		Mesh.Add(*this, Corner + Outward * 0.5, ColourAt(Corner).CopyWithNewOpacity(0.f));
	}
	for (int32 Index = 0; Index < Corners.Num(); ++Index)
	{
		const SlateIndex A = 1 + Index * 2;
		const SlateIndex B = 1 + (Index + 1) % Corners.Num() * 2;
		Mesh.Join(Hub, A, B);
		Mesh.JoinFour(A, A + 1, B + 1, B);
	}
	Draw(Mesh);
}

void FStickerPainter::Burst(const FVector2D& Centre, double Radius, int32 Spikes, const FStickerPaint& Paint, double Turn)
{
	constexpr double Depth = 0.72;
	const double Edge = FMath::Clamp(Radius * 0.055, 3.0, 9.0);

	// The sides of a spike are closer to the middle than its tip, so an even edge takes more at the tip.
	const auto Ring = [&](double Out, const FVector2D& Shift)
	{
		return MakeBurst(Centre + Shift, Radius + Out * 1.7, Radius * Depth + Out, Spikes, Turn);
	};
	const double Ink = Edge * InkRatio;
	Shape(Ring(Ink + Edge, FVector2D(0.0, Edge * 1.5)), StickerLook::Ink.CopyWithNewOpacity(0.35f));
	Shape(Ring(Ink + Edge, FVector2D::ZeroVector), FLinearColor::White);
	Shape(Ring(Ink, FVector2D::ZeroVector), StickerLook::Ink);
	Shape(Ring(0.0, FVector2D::ZeroVector), Paint.Top, Paint.Bottom);
}

void FStickerPainter::Rays(const FVector2D& Centre, double Radius, int32 Count, const FLinearColor& Colour, double Turn)
{
	FMesh Mesh;
	const double Wide = 360.0 / Count / 4.0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const double Middle = Turn + 360.0 * Index / Count;
		const SlateIndex Hub = Mesh.Add(*this, Centre, Colour);
		const SlateIndex Left = Mesh.Add(*this, Centre + Along(Middle - Wide) * Radius, Colour.CopyWithNewOpacity(0.f));
		const SlateIndex Right = Mesh.Add(*this, Centre + Along(Middle + Wide) * Radius, Colour.CopyWithNewOpacity(0.f));
		Mesh.Join(Hub, Left, Right);
	}
	Draw(Mesh);
}

void FStickerPainter::Disc(const FVector2D& Centre, double Radius, const FLinearColor& Colour)
{
	Box(Centre - FVector2D(Radius), FVector2D(Radius * 2.0), Colour, Radius);
}

void FStickerPainter::Hoop(const FVector2D& Centre, double Radius, const FLinearColor& Colour, double Thickness, double Fraction)
{
	constexpr int32 Segments = 64;
	const double Soft = 1.2 / Fit.GetScale();
	const int32 Count = FMath::CeilToInt32(Segments * FMath::Clamp(Fraction, 0.0, 1.0));
	const double Half = Thickness * 0.5;

	FMesh Mesh;
	for (int32 Index = 0; Index <= Count && Count > 0; ++Index)
	{
		const FVector2D Way = Along(360.0 * Fraction * Index / Count);
		const SlateIndex First = Mesh.Add(*this, Centre + Way * (Radius - Half - Soft), Colour.CopyWithNewOpacity(0.f));
		Mesh.Add(*this, Centre + Way * (Radius - Half), Colour);
		Mesh.Add(*this, Centre + Way * (Radius + Half), Colour);
		Mesh.Add(*this, Centre + Way * (Radius + Half + Soft), Colour.CopyWithNewOpacity(0.f));
		for (SlateIndex Strip = 0; Index > 0 && Strip < 3; ++Strip)
		{
			const SlateIndex A = First - 4 + Strip;
			Mesh.JoinFour(A, A + 1, A + 5, A + 4);
		}
	}
	Draw(Mesh);
}

void FStickerPainter::Button(const FVector2D& Centre, double Radius, const FStickerPaint& Paint, bool bDown)
{
	const double Edge = FMath::Clamp(Radius * 0.05, 4.0, 7.0);
	const double Ink = Edge * InkRatio;
	const double Lip = Radius * 0.1;
	const double Face = Radius - Edge - Ink;
	Disc(Centre + FVector2D(0.0, Edge * 1.5), Radius, StickerLook::Ink.CopyWithNewOpacity(0.35f));
	Disc(Centre, Radius, FLinearColor::White);
	Disc(Centre, Radius - Edge, StickerLook::Ink);
	Disc(Centre, Face, Paint.Lip);

	// The face is not quite as tall as the hole it sits in, which leaves room for its lip.
	const FVector2D Size(Face * 2.0, Face * 2.0 - Lip);
	const FVector2D At = Centre - FVector2D(Face) + FVector2D(0.0, bDown ? Lip : 0.0);
	Gradient(At, Size, bDown ? Paint.Bottom : Paint.Top, Paint.Bottom, Face);
	Box(At + FVector2D(Face * 0.55, Face * 0.13), FVector2D(Face * 0.9, Face * 0.1), FLinearColor::White.CopyWithNewOpacity(bDown ? 0.2f : 0.45f), Face * 0.05);
}

void FStickerPainter::Arrow(const FVector2D& Tip, const FVector2D& Way, double Size, const FLinearColor& Colour)
{
	const FVector2D Forward = Way.GetSafeNormal();
	const FVector2D Side(-Forward.Y, Forward.X);
	const auto Head = [&](double Out) -> TArray<FVector2D>
	{
		return {Tip + Forward * Out * 1.6, Tip - Forward * (Size + Out) + Side * (Size * 0.85 + Out * 1.7), Tip - Forward * (Size + Out) - Side * (Size * 0.85 + Out * 1.7)};
	};
	const double Edge = FMath::Max(2.5, Size * 0.13);
	Shape(Head(Edge * (1.0 + InkRatio)), FLinearColor::White);
	Shape(Head(Edge * InkRatio), StickerLook::Ink);
	Shape(Head(0.0), Colour);
}

void FStickerPainter::Paper(TConstArrayView<FConfettiBit> Bits, TConstArrayView<FLinearColor> Colours, double InAlpha)
{
	constexpr double Long = 15.0;
	constexpr double Short = 9.0;
	FMesh Mesh;
	for (const FConfettiBit& Bit : Bits)
	{
		// The back of the paper is in the shade.
		const FLinearColor& Front = Colours[FMath::Min(FMath::FloorToInt32(Bit.Shade * Colours.Num()), Colours.Num() - 1)];
		const FLinearColor Colour = (Bit.Face > 0.0 ? Front : FMath::Lerp(Front, FLinearColor::Black, 0.35f)).CopyWithNewOpacity(static_cast<float>(InAlpha));
		const FVector2D Up = Along(Bit.Turn) * Long * Bit.Size;
		const FVector2D Side = Along(Bit.Turn + 90.0) * Short * Bit.Size * FMath::Max(0.12, FMath::Abs(Bit.Face));
		const SlateIndex A = Mesh.Add(*this, Bit.At - Up - Side, Colour);
		const SlateIndex B = Mesh.Add(*this, Bit.At + Up - Side, Colour);
		const SlateIndex C = Mesh.Add(*this, Bit.At + Up + Side, Colour);
		const SlateIndex D = Mesh.Add(*this, Bit.At - Up + Side, Colour);
		Mesh.JoinFour(A, B, C, D);
	}
	Draw(Mesh);
}

void FStickerPainter::Rain(TConstArrayView<FConfettiBit> Drops, const FLinearColor& Colour)
{
	constexpr double Long = 46.0;
	constexpr double Half = 2.6;
	FMesh Mesh;
	for (const FConfettiBit& Drop : Drops)
	{
		const SlateIndex Tail = Mesh.Add(*this, Drop.At - FVector2D(0.0, Long * Drop.Size), Colour.CopyWithNewOpacity(0.f));
		const SlateIndex Left = Mesh.Add(*this, Drop.At - FVector2D(Half * Drop.Size, 0.0), Colour);
		const SlateIndex Right = Mesh.Add(*this, Drop.At + FVector2D(Half * Drop.Size, 0.0), Colour);
		const SlateIndex Nose = Mesh.Add(*this, Drop.At + FVector2D(0.0, Half * 1.6 * Drop.Size), Colour);
		Mesh.JoinFour(Tail, Left, Nose, Right);
	}
	Draw(Mesh);
}

void FStickerPainter::Glow(double Depth, const FLinearColor& Colour)
{
	constexpr int32 Bands = 6;
	FMesh Mesh;
	for (int32 Band = 0; Band <= Bands; ++Band)
	{
		const double In = static_cast<double>(Band) / Bands;
		const double Inset = Depth * In;
		const FLinearColor Shade = Colour.CopyWithNewOpacity(Colour.A * static_cast<float>(FMath::Square(1.0 - In)));
		const SlateIndex First = Mesh.Add(*this, FVector2D(Inset, Inset), Shade);
		Mesh.Add(*this, FVector2D(Width - Inset, Inset), Shade);
		Mesh.Add(*this, FVector2D(Width - Inset, Height - Inset), Shade);
		Mesh.Add(*this, FVector2D(Inset, Height - Inset), Shade);
		for (SlateIndex Side = 0; Band > 0 && Side < 4; ++Side)
		{
			const SlateIndex Next = (Side + 1) % 4;
			Mesh.JoinFour(First - 4 + Side, First - 4 + Next, First + Next, First + Side);
		}
	}
	Draw(Mesh);
}

void FStickerPainter::Picture(const FSlateBrush& Brush, const FVector2D& Centre, double Size)
{
	FSlateDrawElement::MakeBox(Out, Layer++, Place(Centre - FVector2D(Size * 0.5), FVector2D(Size)), &Brush, ESlateDrawEffect::None, Dim(FLinearColor::White));
}

void FStickerPainter::Icon(EHudIcon Which, const FVector2D& Centre, double Size)
{
	constexpr int32 Across = 4;
	if (Icons)
	{
		const FVector2f Cell(static_cast<int32>(Which) % Across, static_cast<int32>(Which) / Across);
		FSlateBrush Brush;
		Brush.SetResourceObject(const_cast<UTexture2D*>(Icons));
		Brush.SetUVRegion(FBox2f(Cell / Across, (Cell + FVector2f::UnitVector) / Across));
		Picture(Brush, Centre, Size);
	}
}

void FStickerPainter::Coin(const FVector2D& Centre, double Size)
{
	if (CoinPicture)
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(const_cast<UTexture2D*>(CoinPicture));
		Picture(Brush, Centre, Size);
	}
}
