#include "UI/LockerControls.h"
#include "Core/FootballLook.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Styling/SlateBrush.h"
#include "UI/Coins.h"
#include "UI/LockerWidgets.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	constexpr int32 CardsAcross = 4;

	const TArray<FColor>& SwatchesFor(ESwatches Kind)
	{
		static const auto Hexes = [](std::initializer_list<uint32> Codes)
		{
			TArray<FColor> Colours;
			for (const uint32 Code : Codes)
			{
				Colours.Emplace(Code >> 16 & 0xFF, Code >> 8 & 0xFF, Code & 0xFF);
			}
			return Colours;
		};
		static const TArray<FColor> Skin = Hexes({0xFFE6D2, 0xFFD5B5, 0xF6BE94, 0xE8A878, 0xD08C5C, 0xB87446, 0x9C5E38, 0x7E4A2C, 0x623823, 0x46281A, 0x8FD694, 0x8CB8F0});
		static const TArray<FColor> Hair = Hexes({0x1E1A1C, 0x3E2820, 0x5C3A24, 0x8A5530, 0xB5793E, 0xE0A94E, 0xF9DB8A, 0xF4F0E6, 0x9AA2B0, 0xC8462A, 0xF06CA8, 0x8A5AD8, 0x3F8CF0, 0x2FB8A8, 0x5CC050, 0xF5D030});
		static const TArray<FColor> Any = Hexes({0xF5F5F8, 0xA8AEBC, 0x5A6072, 0x1C1C22, 0xE22D28, 0xFF7A1E, 0xFFC828, 0xFFF06A, 0x9BE03C, 0x32AA50, 0x0E6B4C, 0x2CD0C0, 0x46AFF5, 0x195ADC, 0x1C264A, 0x8246D2, 0xC858E0, 0xFA82B4, 0xE0286E, 0x7A1E2E, 0x784A2C, 0xDEB280});
		return Kind == ESwatches::Skin ? Skin : Kind == ESwatches::Hair ? Hair : Any;
	}

	EPictureOf PictureOf(EWardrobe Kind, FName Item)
	{
		const FWardrobeItem* Known = Wardrobe::Find(Kind, Item);
		switch (Kind)
		{
		case EWardrobe::Hair:
		case EWardrobe::HeadItem:
		case EWardrobe::Ears: return EPictureOf::Head;
		case EWardrobe::Jaw:
		case EWardrobe::Nose:
		case EWardrobe::Beard:
		case EWardrobe::FaceItem: return EPictureOf::Face;
		case EWardrobe::BodyItem: return Known && Known->bOnBack ? EPictureOf::Back : EPictureOf::Chest;
		case EWardrobe::Extra: return Item == "Gloves" ? EPictureOf::Hips : EPictureOf::Chest;
		case EWardrobe::Shorts: return EPictureOf::Hips;
		case EWardrobe::Socks:
		case EWardrobe::Boots:
		case EWardrobe::Knees: return EPictureOf::Legs;
		default: return EPictureOf::Chest;
		}
	}

	TSharedRef<STextBlock> Words(const TAttribute<FText>& Text, int32 Size)
	{
		return SNew(STextBlock).Text(Text).Font(LockerLook::Font(Size)).ColorAndOpacity(StickerLook::Ink);
	}
}

TSharedPtr<SWidget> FLockerControls::Find(FName Name) const
{
	const TWeakPtr<SWidget>* Widget = Named.Find(Name);
	return Widget ? Widget->Pin() : nullptr;
}

FName FLockerControls::NewTag()
{
	return FName("Row", ++Tags);
}

void FLockerControls::Tick(double Now)
{
	constexpr double Settle = 0.15;

	if (SeenRevision != Session->GetRevision())
	{
		SeenRevision = Session->GetRevision();
		SeenAt = Now;
	}
	if (Now - SeenAt >= Settle)
	{
		Pictured = Session->Get();
	}
}

void FLockerControls::Row(const TSharedRef<SWidget>& Widget, TFunction<bool()> IsNeeded)
{
	if (IsNeeded)
	{
		Widget->SetVisibility(TAttribute<EVisibility>::CreateLambda([IsNeeded]() { return IsNeeded() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; }));
	}
	Page->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, Sizes.RowGap)[Widget];
}

void FLockerControls::Heading(const FText& Text, TFunction<bool()> IsNeeded)
{
	static const FSlateRoundedBoxBrush Line(StickerLook::Ink.CopyWithNewOpacity(0.25f), 2.f);
	Row(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(Text, Sizes.HeadingText)]
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(14.f, 4.f, 0.f, 0.f)
		[
			SNew(SBox).HeightOverride(4.f)[SNew(SImage).Image(&Line)]
		], MoveTemp(IsNeeded));
}

TSharedRef<SWidget> FLockerControls::Action(FName Name, const TAttribute<FText>& Label, FSimpleDelegate OnChosen, TAttribute<bool> bPicked, TAttribute<bool> bEnabled)
{
	FPlatePaint Paint;
	Paint.Picked = LockerLook::Blue;
	Paint.PickedEdge = LockerLook::DeepBlue;
	Paint.Radius = Sizes.ActionHeight * 0.5f - 1.f;
	const TSharedRef<SWidget> Button = SNew(SBox).HeightOverride(Sizes.ActionHeight)
		[
			SNew(SPlate)
			.Paint(Paint)
			.Picked(bPicked)
			.IsEnabled(bEnabled)
			.Padding(FMargin(Sizes.ActionPadding, 0.f))
			.OnChosen(OnChosen)
			[
				SNew(STextBlock).Text(Label).Font(LockerLook::Font(Sizes.RowText)).ColorAndOpacity_Lambda([bPicked]() { return FSlateColor(bPicked.Get() ? FLinearColor::White : StickerLook::Ink); })
			]
		];
	Remember(Name, Button->GetChildren()->GetChildAt(0));
	return Button;
}

TSharedRef<SWidget> FLockerControls::LookCard(FName Name, const TSharedRef<SWidget>& Picture, const TAttribute<FText>& Label, TAttribute<bool> bPicked, FSimpleDelegate OnChosen)
{
	FPlatePaint Paint;
	Paint.EdgeWidth = 5.f;
	const TSharedRef<SWidget> Made = SNew(SPlate)
		.Paint(Paint)
		.Padding(FMargin(12.f, 9.f))
		.Picked(bPicked)
		.OnChosen(OnChosen)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).WidthOverride(Sizes.PresetPicture).HeightOverride(Sizes.PresetPicture).HAlign(HAlign_Center).VAlign(VAlign_Center)[Picture]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f, 0.f, 0.f)[Words(Label, Sizes.MessageText)]
		];
	Remember(Name, Made);
	return Made;
}

TSharedRef<SWidget> FLockerControls::Picture(FName Name, EPictureOf Of, TFunction<void(FAppearance&)> With, float Size)
{
	const TSharedRef<SBox> Frame = SNew(SBox).WidthOverride(Size).HeightOverride(Size);
	if (Pictures)
	{
		Frame->SetContent(SNew(SImage).Image_Lambda([this, Name, Of, With]()
		{
			FAppearance Shown = Pictured;
			With(Shown);
			return Pictures->Take(Name, Shown, Of);
		}));
	}
	return Frame;
}

TSharedRef<SWidget> FLockerControls::FaceIcon(int32 Cell, TFunction<TPair<FColor, FColor>()> Colours, const FLinearColor& View, FVector2D Size)
{
	UMaterialInstanceDynamic* Ink = FootballLook::FaceIcon();
	Inks.Emplace(Ink);
	Ink->SetScalarParameterValue(TEXT("Index"), Cell);
	Ink->SetVectorParameterValue(TEXT("View"), View);

	const TSharedRef<FSlateBrush> Brush = MakeShared<FSlateBrush>();
	Brush->SetResourceObject(Ink);
	return SNew(SBox).WidthOverride(static_cast<float>(Size.X)).HeightOverride(static_cast<float>(Size.Y))
		[
			SNew(SImage).Image_Lambda([Ink, Brush, Colours]()
			{
				const TPair<FColor, FColor> Now = Colours();
				Ink->SetVectorParameterValue(TEXT("First"), Now.Key);
				Ink->SetVectorParameterValue(TEXT("Second"), Now.Value);
				return &*Brush;
			})
		];
}

TSharedRef<SWidget> FLockerControls::Card(EWardrobe Kind, FName Item, const FText& Label, const TSharedRef<SWidget>& Picture, TAttribute<bool> bPicked, FSimpleDelegate OnChosen)
{
	FPlatePaint Paint;
	Paint.EdgeWidth = 5.f;
	const TSharedRef<SWidget> Made = SNew(SPlate)
		.Paint(Paint)
		.Picked(bPicked)
		.Padding(Sizes.CardPadding)
		.OnChosen(OnChosen)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SBox).WidthOverride(Sizes.CardPicture).HeightOverride(Sizes.CardPicture).HAlign(HAlign_Center).VAlign(VAlign_Center)[Picture]
				]
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)
				[
					SNew(SCoins)
					.Coins_Lambda([this, Kind, Item]() { return Wallet.PriceOf(Kind, Item); })
					.FontSize(Sizes.CardText)
					.Plate(true)
					.Visibility_Lambda([this, Kind, Item]() { return Wallet.Owns(Kind, Item) ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 3.f, 0.f, 0.f)
			[
				SNew(SBox).MaxDesiredWidth(Sizes.CardWidth - 16.f)[Words(Label, Sizes.CardText)]
			]
		];
	Remember(Wardrobe::Key(Kind, Item), Made);
	return Made;
}

void FLockerControls::Grid(const TArray<TSharedRef<SWidget>>& Cards)
{
	const TSharedRef<SUniformGridPanel> Panel = SNew(SUniformGridPanel).SlotPadding(FMargin(0.f, 0.f, 8.f, 8.f)).MinDesiredSlotWidth(Sizes.CardWidth);
	for (int32 Index = 0; Index < Cards.Num(); ++Index)
	{
		Panel->AddSlot(Index % CardsAcross, Index / CardsAcross)[Cards[Index]];
	}
	Row(SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Panel]);
}

TSharedRef<SWidget> FLockerControls::CardPicture(EWardrobe Kind, FName Item, TFunction<void(FAppearance&)> With)
{
	if (Item.IsNone())
	{
		static const FSlateRoundedBoxBrush Empty(FLinearColor::Transparent, 26.f, StickerLook::Ink.CopyWithNewOpacity(0.3f), 7.f);
		return SNew(SBox).WidthOverride(52.f).HeightOverride(52.f)[SNew(SImage).Image(&Empty)];
	}

	// Pairs are drawn a little closer together than on the face, so that they can be bigger.
	const FVector2D Pair = FVector2D(0.98, 0.56) * Sizes.CardPicture;
	const FLinearColor PairView(2.09f, 1.2f, 1.f, 0.54f);
	const FVector2D Single(0.89 * Sizes.CardPicture);
	const FLinearColor SingleView(1.f, 1.f, 0.f, 0.f);
	const int32 Cell = Wardrobe::Find(Kind, Item)->Index;
	switch (Kind)
	{
	case EWardrobe::Eyes:
		return FaceIcon(Cell, [this]() { return TPair<FColor, FColor>(Look().Eyes.Colour, Look().Eyes.Second); }, PairView, Pair);
	case EWardrobe::Brows:
		return FaceIcon(Cell, [this]() { return TPair<FColor, FColor>(Look().Brows.Colour, Look().Brows.Colour); }, PairView, Pair);
	case EWardrobe::Mouth:
		return FaceIcon(Cell, [this]() { return TPair<FColor, FColor>(Look().Mouth.Colour, Look().Mouth.Second); }, SingleView, Single);
	case EWardrobe::Cheeks:
		return FaceIcon(Cell, [this]() { return TPair<FColor, FColor>(Look().Cheeks.Colour, Look().Cheeks.Colour); }, PairView, Pair);
	default:
		return Picture(Wardrobe::Key(Kind, Item), PictureOf(Kind, Item), MoveTemp(With), Sizes.CardPicture);
	}
}

void FLockerControls::Cards(EWardrobe Kind, const TLookPart<FName>& Style, TFunction<void(FName)> OnChosen)
{
	TArray<TSharedRef<SWidget>> Made;
	const auto Add = [&](FName Item, const FText& Label)
	{
		const auto With = [Kind, Style, Item](FAppearance& Shown)
		{
			Style(Shown) = Item;
			// Hats and scarves would hide what the cards are there to show.
			if (Kind == EWardrobe::Hair)
			{
				for (FWornItem& Hat : Shown.HeadItems)
				{
					Hat = FWornItem();
				}
			}
			if (Kind == EWardrobe::Pattern || Kind == EWardrobe::Shirt)
			{
				for (FWornItem& Worn : Shown.BodyItems)
				{
					Worn = FWornItem();
				}
			}
		};
		Made.Add(Card(Kind, Item, Label, CardPicture(Kind, Item, With),
			TAttribute<bool>::CreateLambda([this, Style, Item]() { return Read(Style) == Item; }),
			FSimpleDelegate::CreateLambda([this, Style, Item, OnChosen]()
			{
				Session->Change([&Style, Item](FAppearance& Changed) { Style(Changed) = Item; });
				if (OnChosen)
				{
					OnChosen(Item);
				}
			})));
	};
	if (Wardrobe::IsOptional(Kind))
	{
		Add(NAME_None, LOCTEXT("NoItem", "None"));
	}
	for (const FWardrobeItem& Item : Wardrobe::Items(Kind))
	{
		Add(Item.Id, Item.Name);
	}
	Grid(Made);
}

void FLockerControls::ItemCards(EWardrobe Kind, const TLookPart<FWornItem>& Slot, TFunction<void(FName)> OnChosen)
{
	TArray<TSharedRef<SWidget>> Made;
	const auto Add = [&](FName Item, const FText& Label)
	{
		// One that is on already keeps its colours and the way it has been moved.
		const auto Wear = [Kind, Slot, Item](FAppearance& Changed)
		{
			if (Slot(Changed).Item != Item)
			{
				Looks::PutOn(Slot(Changed), Kind, Item);
			}
		};
		Made.Add(Card(Kind, Item, Label, CardPicture(Kind, Item, Wear),
			TAttribute<bool>::CreateLambda([this, Slot, Item]() { return Read(Slot).Item == Item; }),
			FSimpleDelegate::CreateLambda([this, Wear, Item, OnChosen]()
			{
				Session->Change(Wear);
				OnChosen(Item);
			})));
	};
	Add(NAME_None, LOCTEXT("NoItem", "None"));
	for (const FWardrobeItem& Item : Wardrobe::Items(Kind))
	{
		Add(Item.Id, Item.Name);
	}
	Grid(Made);
}

void FLockerControls::ExtraCards()
{
	constexpr EWardrobe Kind = EWardrobe::Extra;

	TArray<TSharedRef<SWidget>> Made;
	for (const FWardrobeItem& Item : Wardrobe::Items(Kind))
	{
		const FName Id = Item.Id;
		Made.Add(Card(Kind, Id, Item.Name, CardPicture(Kind, Id, [Id](FAppearance& Shown) { Shown.GetExtra(Id) = true; }),
			TAttribute<bool>::CreateLambda([this, Id]() { return FAppearance(Look()).GetExtra(Id); }),
			FSimpleDelegate::CreateLambda([this, Id]()
			{
				Session->Change([Id](FAppearance& Changed) { Changed.GetExtra(Id) = !Changed.GetExtra(Id); });
			})));
	}
	Grid(Made);
}

void FLockerControls::Colour(const FText& Label, const TLookPart<FColor>& Part, ESwatches Swatches, bool bOpen, TFunction<bool()> IsNeeded)
{
	const TSharedRef<bool> bShown = MakeShared<bool>(bOpen);
	const FName Tag = NewTag();

	static const FSlateRoundedBoxBrush Chip(FLinearColor::White, StickerLook::Ink, 4.f);
	FPlatePaint Paint;
	Paint.Radius = Sizes.Opener.Y * 0.375f;
	const TSharedRef<SWidget> Opener = SNew(SPlate)
		.Paint(Paint)
		.Picked_Lambda([bShown]() { return *bShown; })
		.Padding(6.f)
		.OnChosen_Lambda([bShown]() { *bShown = !*bShown; })
		[
			SNew(SBox).WidthOverride(Sizes.Opener.X - 18.f).HeightOverride(Sizes.Opener.Y - 14.f)
			[
				SNew(SImage).Image(&Chip).ColorAndOpacity_Lambda([this, Part]() { return FSlateColor(FLinearColor(Read(Part))); })
			]
		];
	Remember(FName(Label.ToString()), Opener);
	Row(SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Words(Label, Sizes.RowText)]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(Sizes.Opener.X).HeightOverride(Sizes.Opener.Y)[Opener]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 4.f)
		[
			SNew(SBox)
			.Visibility_Lambda([bShown]() { return *bShown ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(SColourPicker)
				.Sizes(&Sizes)
				.Swatches(SwatchesFor(Swatches))
				.Colour_Lambda([this, Part]() { return Read(Part); })
				.OnPicked_Lambda([this, Part, Tag](FColor To, bool bFinished)
				{
					Session->Change([&Part, To](FAppearance& Changed) { Part(Changed) = To; }, Tag);
					if (bFinished)
					{
						Session->FinishStep();
					}
				})
			]
		], MoveTemp(IsNeeded));
}

void FLockerControls::Slider(const FText& Label, const TLookPart<float>& Part, float Lowest, float Highest, TFunction<bool()> IsNeeded)
{
	const FName Tag = NewTag();
	const TSharedRef<SWidget> Dial = SNew(SDial)
		.Sizes(&Sizes)
		.Value_Lambda([this, Part, Lowest, Highest]() { return FMath::GetRangePct(Lowest, Highest, Read(Part)); })
		.Rest(Lowest < 0.f ? 0.5f : 0.f)
		.OnMoved_Lambda([this, Part, Tag, Lowest, Highest](float To)
		{
			Session->Change([&](FAppearance& Changed) { Part(Changed) = FMath::Lerp(Lowest, Highest, To); }, Tag);
		})
		.OnFinished_Lambda([this]() { Session->FinishStep(); });
	Remember(FName(Label.ToString()), Dial);
	Row(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(Sizes.LabelWidth)[Words(Label, Sizes.RowText)]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f)[Dial], MoveTemp(IsNeeded));
}

void FLockerControls::Toggle(const FText& Label, const TLookPart<bool>& Part, TFunction<bool()> IsNeeded)
{
	const TSharedRef<SWidget> Switch = LockerLook::Switch(Sizes,
		TAttribute<bool>::CreateLambda([this, Part]() { return Read(Part); }),
		FSimpleDelegate::CreateLambda([this, Part]() { Session->Change([&Part](FAppearance& Changed) { Part(Changed) = !Part(Changed); }); }));
	Remember(FName(Label.ToString()), Switch);
	Row(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Words(Label, Sizes.RowText)]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox).WidthOverride(Sizes.Toggle.X).HeightOverride(Sizes.Toggle.Y)[Switch]
		], MoveTemp(IsNeeded));
}

void FLockerControls::Sides(const FText& Label, const TLookPart<ESides>& Part, TFunction<bool()> IsNeeded)
{
	const TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Words(Label, Sizes.RowText)];
	for (const auto& [Side, Name] : {TPair<ESides, FText>(ESides::Both, LOCTEXT("BothSides", "Both")), TPair<ESides, FText>(ESides::Left, LOCTEXT("LeftSide", "Left")), TPair<ESides, FText>(ESides::Right, LOCTEXT("RightSide", "Right"))})
	{
		Buttons->AddSlot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
		[
			Action(FName(Label.ToString() + TEXT(".") + Name.ToString()), Name,
				FSimpleDelegate::CreateLambda([this, Part, Side]() { Session->Change([&Part, Side](FAppearance& Changed) { Part(Changed) = Side; }); }),
				TAttribute<bool>::CreateLambda([this, Part, Side]() { return Read(Part) == Side; }))
		];
	}
	Row(Buttons, MoveTemp(IsNeeded));
}

void FLockerControls::Number(const FText& Label, const TLookPart<int32>& Part, int32 Highest)
{
	const FName Tag = NewTag();
	const auto Step = [this, Part, Highest, Tag](int32 By)
	{
		// Round and round, so that 0 and the highest are next to each other.
		return FSimpleDelegate::CreateLambda([this, Part, Highest, Tag, By]()
		{
			Session->Change([&](FAppearance& Changed) { Part(Changed) = (Part(Changed) + By + Highest + 1) % (Highest + 1); }, Tag);
		});
	};
	const TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Words(Label, Sizes.RowText)];
	const auto Add = [&Buttons](const TSharedRef<SWidget>& Widget) { Buttons->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f, 0.f, 0.f)[Widget]; };
	Add(Action("Number.Down10", INVTEXT("-10"), Step(-10)));
	Add(Action("Number.Down", INVTEXT("-1"), Step(-1)));
	Add(SNew(SBox).WidthOverride(Sizes.NumberText * 2.3f).HAlign(HAlign_Center)[Words(TAttribute<FText>::CreateLambda([this, Part]() { return FText::AsNumber(Read(Part)); }), Sizes.NumberText)]);
	Add(Action("Number.Up", INVTEXT("+1"), Step(1)));
	Add(Action("Number.Up10", INVTEXT("+10"), Step(10)));
	Row(Buttons);
}

void FLockerControls::Sliders(TFunctionRef<void(TFunction<bool()>)> Build, FSimpleDelegate OnReset, TFunction<bool()> IsNeeded)
{
	const TSharedRef<bool> bShown = MakeShared<bool>(false);
	Row(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			Action("Adjust", LOCTEXT("Adjust", "Adjust"), FSimpleDelegate::CreateLambda([bShown]() { *bShown = !*bShown; }), TAttribute<bool>::CreateLambda([bShown]() { return *bShown; }))
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
		[
			SNew(SBox).Visibility_Lambda([bShown]() { return *bShown ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			[
				Action("PutBack", LOCTEXT("PutBack", "Put Back"), OnReset)
			]
		], IsNeeded);
	Build([bShown, IsNeeded]() { return *bShown && IsNeeded(); });
}

void FLockerControls::FaceFit(const TLookPart<FFacePart>& Part, bool bPair, const FText& Spacing, TFunction<bool()> IsWorn)
{
	Sliders([&](TFunction<bool()> IsNeeded)
	{
		const auto Add = [&](const FText& Label, float FFaceFit::*Which) { Slider(Label, [Part, Which](FAppearance& Look) -> float& { return Part(Look).Fit.*Which; }, -1.f, 1.f, IsNeeded); };
		Add(LOCTEXT("FitWidth", "Width"), &FFaceFit::Width);
		Add(LOCTEXT("FitHeight", "Height"), &FFaceFit::Height);
		Add(LOCTEXT("FitUp", "Up and Down"), &FFaceFit::Up);
		Add(LOCTEXT("FitAcross", "Side to Side"), &FFaceFit::Across);
		if (!Spacing.IsEmpty())
		{
			Add(Spacing, &FFaceFit::Spacing);
		}
		Add(LOCTEXT("FitTilt", "Tilt"), &FFaceFit::Tilt);
		if (!bPair)
		{
			Toggle(LOCTEXT("Flip", "Flip"), [Part](FAppearance& Look) -> bool& { return Part(Look).bFlip; }, IsNeeded);
		}
	}, FSimpleDelegate::CreateLambda([this, Part]()
	{
		Session->Change([&Part](FAppearance& Changed) { Part(Changed).Fit = ::FFaceFit(); Part(Changed).bFlip = false; });
	}), MoveTemp(IsWorn));
}

void FLockerControls::ItemFit(const TLookPart<FWornItem>& Slot, TFunction<bool()> IsWorn)
{
	Sliders([&](TFunction<bool()> IsNeeded)
	{
		const auto Add = [&](const FText& Label, float FItemFit::*Which) { Slider(Label, [Slot, Which](FAppearance& Look) -> float& { return Slot(Look).Fit.*Which; }, -1.f, 1.f, IsNeeded); };
		Add(LOCTEXT("FitSize", "Size"), &FItemFit::Size);
		Add(LOCTEXT("FitAcross", "Side to Side"), &FItemFit::Across);
		Add(LOCTEXT("FitUp", "Up and Down"), &FItemFit::Up);
		Add(LOCTEXT("FitOut", "Back and Forth"), &FItemFit::Out);
		Add(LOCTEXT("FitTilt", "Tilt"), &FItemFit::Tilt);
		Add(LOCTEXT("FitTurn", "Turn"), &FItemFit::Turn);
		Add(LOCTEXT("FitNod", "Nod"), &FItemFit::Roll);
		Add(LOCTEXT("FitWidth", "Width"), &FItemFit::Width);
		Add(LOCTEXT("FitHeight", "Height"), &FItemFit::Height);
		Add(LOCTEXT("FitDepth", "Depth"), &FItemFit::Depth);
	}, FSimpleDelegate::CreateLambda([this, Slot]()
	{
		Session->Change([&Slot](FAppearance& Changed) { Slot(Changed).Fit = ::FItemFit(); });
	}), MoveTemp(IsWorn));
}

#undef LOCTEXT_NAMESPACE
