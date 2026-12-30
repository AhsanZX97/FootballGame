#include "UI/LockerWidgets.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/ArrangedChildren.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SSafeZone.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SViewport.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	FColor FromMix(const FVector3f& Mix)
	{
		// Mixed as people see colours rather than as light, so that the sliders feel even.
		const FLinearColor Seen = FLinearColor(Mix.X * 360.f, Mix.Y, Mix.Z).HSVToLinearRGB();
		return FColor(FMath::RoundToInt32(Seen.R * 255.f), FMath::RoundToInt32(Seen.G * 255.f), FMath::RoundToInt32(Seen.B * 255.f));
	}

	FVector3f ToMix(const FColor& Colour)
	{
		const FLinearColor Mix = FLinearColor(Colour.R / 255.f, Colour.G / 255.f, Colour.B / 255.f).LinearRGBToHSV();
		return FVector3f(Mix.R / 360.f, Mix.G, Mix.B);
	}
}

const FLockerSizes& FLockerSizes::For(bool bThumbs)
{
	static const FLockerSizes Mouse;
	static const FLockerSizes Thumbs = []()
	{
		FLockerSizes Big;
		Big.bThumbs = true;
		Big.Margin = 26.f;
		Big.RailWidth = 206.f;
		Big.SectionPicture = 102.f;
		Big.SectionText = 22;
		Big.PanelWidth = 906.f;
		Big.PageWidth = 838.f;
		Big.ExitHeight = 128.f;
		Big.ExitText = 40;
		Big.HeadingText = 32;
		Big.RowText = 28;
		Big.MessageText = 24;
		Big.NumberText = 44;
		Big.QuestionText = 38;
		Big.PurseText = 34;
		Big.RowGap = 16.f;
		Big.LabelWidth = 262.f;
		Big.ActionHeight = 90.f;
		Big.ActionPadding = 30.f;
		Big.CardWidth = 208.f;
		Big.CardPicture = 160.f;
		Big.CardText = 21;
		Big.CardPadding = FMargin(4.f, 9.f);
		Big.PresetPicture = 240.f;
		Big.DialHeight = 88.f;
		Big.DialThumb = 60.f;
		Big.DialTrack = 24.f;
		Big.Swatch = 88.f;
		Big.SwatchGap = 16.f;
		Big.Opener = FVector2f(200.f, 88.f);
		Big.Toggle = FVector2f(156.f, 84.f);
		Big.ToggleKnob = 58.f;
		Big.PlayerLeft = 0.365;
		return Big;
	}();
	return bThumbs ? Thumbs : Mouse;
}

FSlateFontInfo LockerLook::Font(int32 Size)
{
	FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", Size);
	Font.LetterSpacing = 20;
	return Font;
}

const FEditableTextBoxStyle& LockerLook::TextBox()
{
	constexpr float Radius = 12.f;
	static const FEditableTextBoxStyle Style = FEditableTextBoxStyle(FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox"))
		.SetBackgroundImageNormal(FSlateRoundedBoxBrush(Paper, Radius, StickerLook::Ink.CopyWithNewOpacity(0.3f), 3.f))
		.SetBackgroundImageHovered(FSlateRoundedBoxBrush(Paper, Radius, Blue.CopyWithNewOpacity(0.5f), 3.f))
		.SetBackgroundImageFocused(FSlateRoundedBoxBrush(Paper, Radius, Blue, 3.f))
		.SetForegroundColor(StickerLook::Ink)
		.SetFocusedForegroundColor(StickerLook::Ink)
		.SetBackgroundColor(FLinearColor::White)
		.SetPadding(FMargin(12.f, 9.f));
	return Style;
}

TSharedRef<SWidget> LockerLook::FitScreen(const FLockerSizes& Sizes, const TSharedRef<SWidget>& Layout)
{
	constexpr float DesignWidth = 1920.f;
	constexpr float DesignHeight = 1080.f;

	if (!Sizes.bThumbs)
	{
		return SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
			[
				SNew(SBox).WidthOverride(DesignWidth).HeightOverride(DesignHeight)[Layout]
			];
	}

	const TSharedRef<SDPIScaler> Scaler = SNew(SDPIScaler)[Layout];
	Scaler->SetDPIScale(TAttribute<float>::CreateLambda([Weak = TWeakPtr<SWidget>(Scaler)]()
	{
		const auto SizeOf = [](const TSharedPtr<SWidget>& Widget) { return Widget ? FVector2D(Widget->GetTickSpaceGeometry().GetLocalSize()) : FVector2D::ZeroVector; };

		// Before it has been on screen for a frame, the game's window is the best guess.
		FVector2D Room = SizeOf(Weak.Pin());
		Room = Room.IsNearlyZero() ? SizeOf(FSlateApplication::Get().GetGameViewport()) : Room;
		return Room.IsNearlyZero() ? 1.f : static_cast<float>(FMath::Min(Room.X / DesignWidth, Room.Y / DesignHeight));
	}));
	return SNew(SSafeZone)[Scaler];
}

TSharedRef<SWidget> LockerLook::Panel(const FLinearColor& Fill, const FMargin& Padding, const TSharedRef<SWidget>& Content)
{
	constexpr float Radius = 42.f;
	constexpr float White = 7.f;
	constexpr float Navy = 5.f;

	// Kept for the life of the program, one for each colour a panel comes in.
	static TMap<FLinearColor, TUniquePtr<FSlateRoundedBoxBrush>> Faces;
	static const FSlateRoundedBoxBrush Edge(FLinearColor::White, Radius);
	static const FSlateRoundedBoxBrush Outline(StickerLook::Ink, Radius - White);
	TUniquePtr<FSlateRoundedBoxBrush>& Face = Faces.FindOrAdd(Fill);
	if (!Face)
	{
		Face = MakeUnique<FSlateRoundedBoxBrush>(Fill, Radius - White - Navy);
	}

	// Swallows clicks, so that a drag that starts here does not turn the player.
	const auto Swallow = FPointerEventHandler::CreateLambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); });
	return SNew(SBorder).BorderImage(&Edge).Padding(White).OnMouseButtonDown(Swallow)
		[
			SNew(SBorder).BorderImage(&Outline).Padding(Navy)
			[
				SNew(SBorder).BorderImage(Face.Get()).Padding(Padding)
				[
					Content
				]
			]
		];
}

TSharedRef<SWidget> LockerLook::Switch(const FLockerSizes& Sizes, const TAttribute<bool>& bOn, const FSimpleDelegate& OnFlipped)
{
	/** How far the knob is from the middle at either end. */
	const double Travel = (Sizes.Toggle.X - Sizes.ToggleKnob) * 0.5 - 8.0;

	FPlatePaint Paint;
	Paint.Fill = Paint.Hovered = StickerLook::Hex(0xC9CFDC);
	Paint.Picked = Blue;
	Paint.PickedEdge = DeepBlue;
	Paint.Radius = Sizes.Toggle.Y * 0.5f;
	static const FSlateRoundedBoxBrush Knob(FLinearColor::White, StickerLook::Ink.CopyWithNewOpacity(0.5f), 3.f);

	return SNew(SPlate)
		.Paint(Paint)
		.Padding(0.f)
		.Picked(bOn)
		.OnChosen(OnFlipped)
		[
			SNew(SBox).WidthOverride(Sizes.ToggleKnob).HeightOverride(Sizes.ToggleKnob)
			.RenderTransform_Lambda([bOn, Travel]() { return FSlateRenderTransform(FVector2D(bOn.Get() ? Travel : -Travel, 0.0)); })
			[
				SNew(SImage).Image(&Knob)
			]
		];
}

void SPlate::Construct(const FArguments& Args)
{
	const FPlatePaint& Paint = Args._Paint;
	Normal = FSlateRoundedBoxBrush(Paint.Fill, Paint.Radius, Paint.Edge, Paint.EdgeWidth);
	Hovered = FSlateRoundedBoxBrush(Paint.Hovered, Paint.Radius, Paint.PickedEdge.CopyWithNewOpacity(0.5f), Paint.EdgeWidth);
	Chosen = FSlateRoundedBoxBrush(Paint.Picked, Paint.Radius, Paint.PickedEdge, Paint.EdgeWidth);
	Picked = Args._Picked;

	const FSimpleDelegate OnChosen = Args._OnChosen;
	SButton::Construct(SButton::FArguments()
		.ButtonStyle(&StickerLook::BlankStyle())
		.TouchMethod(EButtonTouchMethod::PreciseTap) // Leaves a finger that starts to move free to scroll the page.
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.ContentPadding(Args._Padding)
		.OnClicked_Lambda([OnChosen]()
		{
			MenuSound::Play(EMenuSound::Pick);
			OnChosen.ExecuteIfBound();
			return FReply::Handled();
		})
		[
			Args._Content.Widget
		]);
}

int32 SPlate::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const
{
	constexpr float Faded = 0.4f;

	const bool bUsable = IsEnabled() && bParentEnabled;
	const FWidgetStyle Shade = bUsable ? WidgetStyle : FWidgetStyle(WidgetStyle).BlendOpacity(Faded);
	const FSlateBrush& Brush = Picked.Get() ? Chosen : bUsable && (IsHovered() || HasKeyboardFocus()) ? Hovered : Normal;
	FSlateBrush Tinted = Brush;
	Tinted.OutlineSettings.Color = Brush.OutlineSettings.Color.GetSpecifiedColor() * FLinearColor(1.f, 1.f, 1.f, Shade.GetColorAndOpacityTint().A);
	FSlateDrawElement::MakeBox(Out, Layer++, Geometry.ToPaintGeometry(), &Tinted, ESlateDrawEffect::None, Brush.GetTint(Shade) * Shade.GetColorAndOpacityTint());

	// Painted as if enabled, because Slate's own disabled effect turns everything to mud.
	FArrangedChildren Children(EVisibility::Visible);
	ArrangeChildren(Geometry, Children);
	for (int32 Index = 0; Index < Children.Num(); ++Index)
	{
		Layer = Children[Index].Widget->Paint(Args.WithNewParent(this), Children[Index].Geometry, Culling, Out, Layer, Shade, true);
	}
	return Layer;
}

void SDial::Construct(const FArguments& Args)
{
	Value = Args._Value;
	Rest = Args._Rest;
	Sizes = Args._Sizes;
	Colours = Args._Colours;
	OnMoved = Args._OnMoved;
	OnFinished = Args._OnFinished;

	const float ThumbSize = Sizes->DialThumb;
	const float TrackHeight = Sizes->DialTrack;
	Track = FSlateRoundedBoxBrush(StickerLook::Ink.CopyWithNewOpacity(0.22f), TrackHeight * 0.5f);
	Filled = FSlateRoundedBoxBrush(LockerLook::Blue, TrackHeight * 0.5f);
	Thumb = FSlateRoundedBoxBrush(FLinearColor::White, ThumbSize * 0.5f, StickerLook::Ink, 4.f);
	HeldThumb = FSlateRoundedBoxBrush(FLinearColor::White, ThumbSize * 0.5f, LockerLook::Blue, 6.f);
}

int32 SDial::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const
{
	const float ThumbSize = Sizes->DialThumb;
	const float TrackHeight = Sizes->DialTrack;
	const FVector2f Size(Geometry.GetLocalSize());
	const float Run = Size.X - ThumbSize;
	const float Middle = Size.Y * 0.5f;
	const auto Area = [&Geometry](const FVector2f& At, const FVector2f& Extent) { return Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(At)); };
	const auto Box = [&](const FSlateBrush& Brush, const FVector2f& At, const FVector2f& Extent)
	{
		FSlateDrawElement::MakeBox(Out, Layer++, Area(At, Extent), &Brush, ESlateDrawEffect::None, Brush.GetTint(WidgetStyle) * WidgetStyle.GetColorAndOpacityTint());
	};

	const float At = FMath::Clamp(Value.Get(), 0.f, 1.f);
	const FVector2f TrackAt(0.f, Middle - TrackHeight * 0.5f);
	if (const TArray<FLinearColor> Stops = Colours.Get(); Stops.Num() > 1)
	{
		TArray<FSlateGradientStop> Gradient;
		for (int32 Index = 0; Index < Stops.Num(); ++Index)
		{
			Gradient.Emplace(FVector2f(Size.X * Index / (Stops.Num() - 1), 0.f), Stops[Index]);
		}
		FSlateDrawElement::MakeGradient(Out, Layer++, Area(TrackAt, FVector2f(Size.X, TrackHeight)), MoveTemp(Gradient), Orient_Vertical, ESlateDrawEffect::None, FVector4f(1.f, 1.f, 1.f, 1.f) * (TrackHeight * 0.5f));
	}
	else
	{
		Box(Track, TrackAt, FVector2f(Size.X, TrackHeight));
		const float From = ThumbSize * 0.5f + Run * FMath::Min(At, Rest);
		const float To = ThumbSize * 0.5f + Run * FMath::Max(At, Rest);
		if (To - From > TrackHeight)
		{
			Box(Filled, FVector2f(From, TrackAt.Y), FVector2f(To - From, TrackHeight));
		}
	}
	Box(HasMouseCapture() || HasKeyboardFocus() ? HeldThumb : Thumb, FVector2f(Run * At, Middle - ThumbSize * 0.5f), FVector2f(ThumbSize));
	return Layer;
}

void SDial::MoveTo(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const float ThumbSize = Sizes->DialThumb;
	const float Along = static_cast<float>(Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition()).X);
	const float Run = FMath::Max(1.f, static_cast<float>(Geometry.GetLocalSize().X) - ThumbSize);
	float To = FMath::Clamp((Along - ThumbSize * 0.5f) / Run, 0.f, 1.f);

	// Makes it easy to put a slider back where it started.
	constexpr float Snap = 0.02f;
	To = !Colours.IsSet() && FMath::Abs(To - Rest) < Snap ? Rest : To;
	OnMoved.ExecuteIfBound(To);
}

FReply SDial::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FReply::Unhandled();
	}
	if (Event.IsTouchEvent())
	{
		Touched = FVector2D(Event.GetScreenSpacePosition());
		return FReply::Handled();
	}
	return TakeHold(Geometry, Event);
}

FReply SDial::TakeHold(const FGeometry& Geometry, const FPointerEvent& Event)
{
	Touched.Reset();
	MoveTo(Geometry, Event);
	return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this), EFocusCause::Mouse);
}

FReply SDial::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Touched.IsSet())
	{
		const FVector2D Moved = FVector2D(Event.GetScreenSpacePosition()) - *Touched;
		const bool bSideways = FMath::Abs(Moved.X) > FMath::Abs(Moved.Y) && FMath::Abs(Moved.X) > FSlateApplication::Get().GetDragTriggerDistance();
		return bSideways ? TakeHold(Geometry, Event) : FReply::Unhandled();
	}
	if (!HasMouseCapture())
	{
		return FReply::Unhandled();
	}
	MoveTo(Geometry, Event);
	return FReply::Handled();
}

FReply SDial::OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const bool bTapped = Touched.IsSet();
	Touched.Reset();
	if (bTapped)
	{
		MoveTo(Geometry, Event);
	}
	else if (!HasMouseCapture())
	{
		return FReply::Unhandled();
	}
	OnFinished.ExecuteIfBound();
	return FReply::Handled().ReleaseMouseCapture();
}

void SDial::OnMouseLeave(const FPointerEvent& Event)
{
	SLeafWidget::OnMouseLeave(Event);

	// The page has taken the finger to scroll with, or it has slid off.
	Touched.Reset();
}

FReply SDial::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	constexpr float Step = 0.05f;

	const float Way = Event.GetKey() == EKeys::Right ? 1.f : Event.GetKey() == EKeys::Left ? -1.f : 0.f;
	if (Way == 0.f)
	{
		return FReply::Unhandled();
	}
	OnMoved.ExecuteIfBound(FMath::Clamp(Value.Get() + Way * Step, 0.f, 1.f));
	return FReply::Handled();
}

void SColourPicker::Construct(const FArguments& Args)
{
	Sizes = Args._Sizes;
	const float SwatchSize = Sizes->Swatch;
	Colour = Args._Colour;
	OnPicked = Args._OnPicked;

	const TSharedRef<SWrapBox> Swatches = SNew(SWrapBox).PreferredSize(Sizes->PageWidth - 17.f).InnerSlotPadding(FVector2D(Sizes->SwatchGap));
	for (const FColor& Swatch : Args._Swatches)
	{
		FPlatePaint Paint;
		Paint.Fill = Paint.Hovered = Paint.Picked = Swatch;
		Paint.Edge = StickerLook::Ink.CopyWithNewOpacity(0.35f);
		Paint.PickedEdge = StickerLook::Ink;
		Paint.Radius = SwatchSize * 0.5f;
		Paint.EdgeWidth = 5.f;
		Swatches->AddSlot()
		[
			SNew(SBox).WidthOverride(SwatchSize).HeightOverride(SwatchSize)
			[
				SNew(SPlate)
				.Paint(Paint)
				.Picked_Lambda([this, Swatch]() { return Colour.Get() == Swatch; })
				.OnChosen_Lambda([this, Swatch]() { OnPicked.ExecuteIfBound(Swatch, true); })
			]
		];
	}

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Swatches]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)[MakeSliders()]
	];
}

TSharedRef<SWidget> SColourPicker::MakeSliders()
{
	const auto Dial = [this](int32 Part, TFunction<TArray<FLinearColor>()> Stops)
	{
		return SNew(SDial)
			.Sizes(Sizes)
			.Value_Lambda([this, Part]() { return Mix()[Part]; })
			.Colours_Lambda(MoveTemp(Stops))
			.OnMoved_Lambda([this, Part](float To)
			{
				FVector3f New = Mix();
				New[Part] = To;
				Remix(New);
			})
			.OnFinished_Lambda([this]() { OnPicked.ExecuteIfBound(Colour.Get(), true); });
	};
	const auto Hues = []()
	{
		TArray<FLinearColor> Stops;
		for (int32 Index = 0; Index <= 6; ++Index)
		{
			Stops.Add(FromMix(FVector3f(FMath::Min(Index / 6.f, 0.999f), 0.9f, 1.f)));
		}
		return Stops;
	};
	const auto Strengths = [this]() { const FVector3f Now = Mix(); return TArray<FLinearColor>{FromMix({Now.X, 0.f, FMath::Max(Now.Z, 0.3f)}), FromMix({Now.X, 1.f, FMath::Max(Now.Z, 0.3f)})}; };
	const auto Lights = [this]() { const FVector3f Now = Mix(); return TArray<FLinearColor>{FromMix({Now.X, Now.Y, 0.f}), FromMix({Now.X, Now.Y, 1.f})}; };

	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Dial(0, Hues)]
			+ SVerticalBox::Slot().AutoHeight()[Dial(1, Strengths)]
			+ SVerticalBox::Slot().AutoHeight()[Dial(2, Lights)]
		];
	if (!Sizes->bThumbs)
	{
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(16.f, 0.f, 0.f, 0.f)[MakeCodeBox()];
	}
	return Row;
}

TSharedRef<SWidget> SColourPicker::MakeCodeBox()
{
	return SNew(SBox).WidthOverride(124.f)
		[
			SNew(SEditableTextBox)
			.Style(&LockerLook::TextBox())
			.Font(LockerLook::Font(15))
			.Justification(ETextJustify::Center)
			.SelectAllTextWhenFocused(true)
			.ToolTipText(LOCTEXT("ColourCode", "The colour's code. Type one in to use it"))
			.Text_Lambda([this]() { return FText::FromString(TEXT("#") + Colour.Get().ToHex().Left(6)); })
			.OnTextCommitted_Lambda([this](const FText& Text, ETextCommit::Type How)
			{
				const FString Code = Text.ToString().TrimStartAndEnd().Replace(TEXT("#"), TEXT(""));
				const bool bValid = Code.Len() == 6 && !Code.GetCharArray().ContainsByPredicate([](TCHAR Letter) { return Letter && !FChar::IsHexDigit(Letter); });
				if (bValid && How != ETextCommit::OnCleared)
				{
					OnPicked.ExecuteIfBound(FColor::FromHex(Code).WithAlpha(255), true);
				}
			})
		];
}

FVector3f SColourPicker::Mix() const
{
	if (const FColor Now = Colour.Get(); Now != LastColour)
	{
		const FVector3f Fresh = ToMix(Now);
		LastMix = FVector3f(Fresh.Y > 0.f && Fresh.Z > 0.f ? Fresh.X : LastMix.X, Fresh.Z > 0.f ? Fresh.Y : LastMix.Y, Fresh.Z);
		LastColour = Now;
	}
	return LastMix;
}

void SColourPicker::Remix(const FVector3f& NewMix)
{
	LastMix = NewMix;
	LastColour = FromMix(NewMix);
	OnPicked.ExecuteIfBound(LastColour, false);
}

#undef LOCTEXT_NAMESPACE
