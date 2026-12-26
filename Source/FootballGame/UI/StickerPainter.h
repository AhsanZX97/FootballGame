#pragma once

#include "Core/FootballTypes.h"
#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Rendering/SlateRenderTransform.h"
#include "Styling/SlateBrush.h"
#include "UI/StickerButton.h"

class FSlateWindowElementList;
class UTexture2D;
struct FConfettiBit;
struct FGeometry;
struct FPaintGeometry;

/** The little pictures in T_Icons, in the order Art/Hud/draw_icons.py draws them. The power-ups come first. */
enum class EHudIcon : uint8
{
	Crown = Football::PowerUpCount,
	Cloud,
	Football
};

/** The colours of the match's stickers, to go with the menu's. */
namespace HudLook
{
	inline const FStickerPaint Gold = {StickerLook::Hex(0xFFDC1A), StickerLook::Hex(0xFFA800), StickerLook::Hex(0xF86800)};
	inline const FStickerPaint Green = {StickerLook::Hex(0x7BE04A), StickerLook::Hex(0x35B52F), StickerLook::Hex(0x1C7F22)};
	inline const FStickerPaint Red = {StickerLook::Hex(0xFF6B55), StickerLook::Hex(0xEB2F26), StickerLook::Hex(0xA3130F)};
	inline const FStickerPaint Grey = {StickerLook::Hex(0xAEB9C8), StickerLook::Hex(0x7D8A9C), StickerLook::Hex(0x566273)};
	inline const FLinearColor Paper = StickerLook::Hex(0xFFFDF6);

	const FStickerPaint& PaintOf(EFootballTeam Team);

	/** Lighter at the top and darker at the bottom, like all of them. */
	FStickerPaint PaintOf(const FLinearColor& Colour);
}

/**
 * Draws with what the logo is made of: fat outlined lettering, glossy plates with a white edge, bursts and confetti.
 * For what moves too much to be built out of widgets. Everything is in 1080p pixels from the top left, however big
 * the window is, and text is in the same points as on the menus. Each thing goes on top of what was drawn before it.
 */
class FStickerPainter
{
public:
	enum class EAlign : uint8
	{
		Left,
		Centre,
		Right
	};

	/** What one letter of a headline is up to. */
	struct FLetter
	{
		FVector2D Offset = FVector2D::ZeroVector;
		double Turn = 0.0;
		FVector2D Stretch = FVector2D::UnitVector;
	};

	static constexpr double Height = 1080.0;

	FStickerPainter(const FGeometry& Area, FSlateWindowElementList& InOut, int32 InLayer, const UTexture2D* InIcons, const UTexture2D* InCoin);

	double GetWidth() const { return Width; }
	int32 GetLayer() const { return Layer; }

	/** While one of these lives, everything that is drawn is turned (in degrees), stretched and faded, about a point that stays where it is. */
	class FHold
	{
	public:
		FHold(FStickerPainter& InPainter, const FVector2D& Pivot, double Turn, const FVector2D& Stretch = FVector2D::UnitVector, double Alpha = 1.0);
		~FHold();
		UE_NONCOPYABLE(FHold);

	private:
		FStickerPainter& Painter;
		FSlateRenderTransform Transform;
		double Alpha;
		bool bHeld;
	};

	void Box(const FVector2D& At, const FVector2D& Size, const FLinearColor& Colour, double Radius = 0.0);
	void Gradient(const FVector2D& At, const FVector2D& Size, const FLinearColor& Top, const FLinearColor& Bottom, double Radius = 0.0);

	/** A glossy plate like the menu's buttons. Edge is how wide the white is, and the rest follows from that. */
	void Plate(const FVector2D& At, const FVector2D& Size, const FStickerPaint& Paint, double Radius, double Edge = 5.0);

	/** The white edge and the outline of a plate, with one flat colour in the middle. Returns how far in that starts. */
	double Card(const FVector2D& At, const FVector2D& Size, const FLinearColor& Fill, double Radius, double Edge = 5.0);

	/** Lettering like the menu's, with its middle at Y. */
	void Words(const FText& Text, const FVector2D& At, int32 Size, const FLinearColor& Colour, EAlign Align = EAlign::Centre);

	/** Without the outline, for reading on paper. */
	void Print(const FText& Text, const FVector2D& At, int32 Size, const FLinearColor& Colour = StickerLook::Ink, EAlign Align = EAlign::Left);

	/** Big thick letters with a white edge, each of which can move by itself. */
	void Headline(const FText& Text, const FVector2D& Centre, int32 Size, const FStickerPaint& Paint, TFunctionRef<FLetter(int32 Index)> Pose);

	/** How wide Words and Print come out. */
	static double WidthOf(const FText& Text, int32 Size);
	static double WidthOfPrint(const FText& Text, int32 Size);

	/** The biggest size up to Size at which Words fits in Widest. */
	static int32 SizeToFit(const FText& Text, int32 Size, double Widest);

	/** A shape that can be seen all the way round from its middle, from one colour at the top to another at the bottom. */
	void Shape(TConstArrayView<FVector2D> Corners, const FLinearColor& Top, const FLinearColor& Bottom);
	void Shape(TConstArrayView<FVector2D> Corners, const FLinearColor& Colour) { Shape(Corners, Colour, Colour); }

	/** A comic book's POW: spikes all round, with the sticker's edges. */
	void Burst(const FVector2D& Centre, double Radius, int32 Spikes, const FStickerPaint& Paint, double Turn = 0.0);

	/** Beams that spread out from the middle and fade away. */
	void Rays(const FVector2D& Centre, double Radius, int32 Count, const FLinearColor& Colour, double Turn);

	void Disc(const FVector2D& Centre, double Radius, const FLinearColor& Colour);

	/** The outline of a circle, from the top clockwise to Fraction of the way round. */
	void Hoop(const FVector2D& Centre, double Radius, const FLinearColor& Colour, double Thickness, double Fraction = 1.0);

	/** A round button, pushed down or not. */
	void Button(const FVector2D& Centre, double Radius, const FStickerPaint& Paint, bool bDown);

	/** A fat arrowhead with its point at Tip, pointing along Way. */
	void Arrow(const FVector2D& Tip, const FVector2D& Way, double Size, const FLinearColor& Colour);

	/** Paper in every colour, or rain. */
	void Paper(TConstArrayView<FConfettiBit> Bits, TConstArrayView<FLinearColor> Colours, double Alpha = 1.0);
	void Rain(TConstArrayView<FConfettiBit> Drops, const FLinearColor& Colour);

	/** Colour creeping in from the edges of the screen, Depth deep. */
	void Glow(double Depth, const FLinearColor& Colour);

	void Icon(EHudIcon Which, const FVector2D& Centre, double Size);
	void Icon(EPowerUp Which, const FVector2D& Centre, double Size) { Icon(static_cast<EHudIcon>(Which), Centre, Size); }
	void Coin(const FVector2D& Centre, double Size);

private:
	friend FHold;

	/** Triangles waiting to be drawn together. */
	struct FMesh;

	FPaintGeometry Place(const FVector2D& At, const FVector2D& Size) const;
	FLinearColor Dim(const FLinearColor& Colour) const { return Colour.CopyWithNewOpacity(Colour.A * Alpha); }
	void Type(const FString& Text, const FSlateFontInfo& Font, const FVector2D& Middle, const FLinearColor& Colour, EAlign Align);
	void Draw(const FMesh& Mesh);
	void Picture(const FSlateBrush& Brush, const FVector2D& Centre, double Size);

	FSlateWindowElementList& Out;
	const UTexture2D* Icons;
	const UTexture2D* CoinPicture;
	int32 Layer;

	/** From 1080p pixels to the window: how big, where from, and then with whatever is held on top. */
	FSlateLayoutTransform Fit;
	FSlateRenderTransform Here;
	double Width;
	double Alpha = 1.0;
	bool bTurned = false;
};
