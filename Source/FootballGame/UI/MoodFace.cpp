#include "UI/MoodFace.h"
#include "Rendering/DrawElements.h"
#include "UI/LockerWidgets.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"

void SMoodFace::Construct(const FArguments& Args)
{
	Mood = Args._Mood;
	Size = Args._Size;
}

int32 SMoodFace::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const
{
	// All in radiuses of the face, from its middle.
	constexpr float Outline = 0.13f;
	constexpr float EyeAcross = 0.34f;
	constexpr float EyeUp = 0.2f;
	constexpr float EyeSize = 0.13f;
	constexpr float MouthAcross = 0.44f;
	constexpr float MouthDown = 0.36f;
	constexpr float MouthBend = 0.24f;
	constexpr float MouthThickness = 0.075f;

	/** Enough of them to look like a line. */
	constexpr int32 MouthDots = 25;

	static const FSlateRoundedBoxBrush Round(FLinearColor::White);
	const FLinearColor Fill = Mood == EMood::Bad ? StickerLook::Hex(0xFF7D66) : Mood == EMood::Okay ? StickerLook::Hex(0xFFD02E) : StickerLook::Hex(0x74DC4C);
	const FVector2f Whole(Geometry.GetLocalSize());
	const float Radius = FMath::Min(Whole.X, Whole.Y) * 0.5f;
	const auto Disc = [&](const FVector2f& At, float DiscRadius, const FLinearColor& Colour)
	{
		const FVector2f Corner = Whole * 0.5f + (At - FVector2f(DiscRadius)) * Radius;
		FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(FVector2f(DiscRadius * Radius * 2.f), FSlateLayoutTransform(Corner)), &Round, ESlateDrawEffect::None, Colour * WidgetStyle.GetColorAndOpacityTint());
	};

	Disc(FVector2f::ZeroVector, 1.f, StickerLook::Ink);
	++Layer;
	Disc(FVector2f::ZeroVector, 1.f - Outline, Fill);
	++Layer;
	for (const float Side : {-1.f, 1.f})
	{
		Disc(FVector2f(Side * EyeAcross, -EyeUp), EyeSize, StickerLook::Ink);
	}
	const float Bend = Mood == EMood::Bad ? -MouthBend : Mood == EMood::Okay ? 0.f : MouthBend;
	for (int32 Dot = 0; Dot < MouthDots; ++Dot)
	{
		const float Along = 2.f * Dot / (MouthDots - 1) - 1.f;
		Disc(FVector2f(Along * MouthAcross, MouthDown + Bend * (0.5f - Along * Along)), MouthThickness, StickerLook::Ink);
	}
	return Layer + 1;
}

void SMoodPicker::Construct(const FArguments& Args)
{
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (const EMood Mood : {EMood::Bad, EMood::Okay, EMood::Great})
	{
		FPlatePaint Paint;
		Paint.Picked = LockerLook::PaleGold;
		Paint.PickedEdge = LockerLook::Gold;
		const TSharedRef<SWidget> Button = SNew(SPlate)
			.Paint(Paint)
			.Padding(0.f)
			.Picked_Lambda([Picked = Args._Picked, Mood]() { return Picked.Get(TOptional<EMood>()) == Mood; })
			.OnChosen_Lambda([OnPicked = Args._OnPicked, Mood]() { OnPicked.ExecuteIfBound(Mood); })
			[
				SNew(SMoodFace).Mood(Mood).Size(Args._FaceSize)
			];
		Buttons.Add(Mood, Button);
		Row->AddSlot().FillWidth(1.f).Padding(Mood == EMood::Bad ? 0.f : Args._Gap, 0.f, 0.f, 0.f)
		[
			SNew(SBox).HeightOverride(Args._Height)[Button]
		];
	}
	ChildSlot[Row];
}
