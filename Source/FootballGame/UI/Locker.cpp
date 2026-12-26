#include "UI/Locker.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Locker/LockerSave.h"
#include "UI/Coins.h"
#include "UI/LockerControls.h"
#include "UI/LockerWidgets.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SSafeZone.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SViewport.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	// Laid out for this size and scaled to fit the window, like the menu.
	constexpr float DesignWidth = 1920.f;
	constexpr float DesignHeight = 1080.f;

	constexpr float ExitGap = 16.f;

	/** Between the coins and the panel. */
	constexpr float PurseGap = 22.f;

	/** One page of the locker, and where the camera goes for it. */
	struct FTab
	{
		FText Name;
		EStageView View;
	};

	TArray<FTab> TabsIn(ELockerSection Section)
	{
		switch (Section)
		{
		case ELockerSection::Face:
			return {{LOCTEXT("TabEyes", "Eyes"), EStageView::Face}, {LOCTEXT("TabBrows", "Brows"), EStageView::Face}, {LOCTEXT("TabNose", "Nose"), EStageView::Face}, {LOCTEXT("TabMouth", "Mouth"), EStageView::Face}, {LOCTEXT("TabCheeks", "Cheeks"), EStageView::Face}};
		case ELockerSection::Hair:
			return {{LOCTEXT("TabHair", "Hair"), EStageView::Head}, {LOCTEXT("TabBeard", "Beard"), EStageView::Face}};
		case ELockerSection::Accessories:
			return {{LOCTEXT("TabHead", "Head"), EStageView::Head}, {LOCTEXT("TabFace", "Face"), EStageView::Face}, {LOCTEXT("TabBody", "Body"), EStageView::Whole}};
		case ELockerSection::Kit:
			return {{LOCTEXT("TabShirt", "Shirt"), EStageView::Chest}, {LOCTEXT("TabShorts", "Shorts"), EStageView::Whole}, {LOCTEXT("TabSocks", "Socks"), EStageView::Legs}, {LOCTEXT("TabBoots", "Boots"), EStageView::Legs}, {LOCTEXT("TabExtras", "Extras"), EStageView::Whole}};
		default:
			return {{FText::GetEmpty(), EStageView::Whole}};
		}
	}

	struct FSectionInfo
	{
		ELockerSection Section;
		const TCHAR* Id;
		FText Name;
		EPictureOf Of;
	};

	const TArray<FSectionInfo>& Sections()
	{
		static const TArray<FSectionInfo> All = {
			{ELockerSection::Face, TEXT("Face"), LOCTEXT("SectionFace", "Face"), EPictureOf::Face},
			{ELockerSection::Body, TEXT("Body"), LOCTEXT("SectionBody", "Body"), EPictureOf::Whole},
			{ELockerSection::Hair, TEXT("Hair"), LOCTEXT("SectionHair", "Hair"), EPictureOf::Head},
			{ELockerSection::Accessories, TEXT("Accessories"), LOCTEXT("SectionAccessories", "Accessories"), EPictureOf::Head},
			{ELockerSection::Kit, TEXT("Kit"), LOCTEXT("SectionKit", "Kit"), EPictureOf::Chest},
			{ELockerSection::Presets, TEXT("Presets"), LOCTEXT("SectionPresets", "Presets"), EPictureOf::Whole}};
		return All;
	}

	/** What the picture on each section's button shows, over and above the current look. */
	void Pose(ELockerSection Section, FAppearance& Look)
	{
		if (Section == ELockerSection::Hair || Section == ELockerSection::Accessories)
		{
			for (FWornItem& Hat : Look.HeadItems)
			{
				Hat = FWornItem();
			}
		}
		if (Section == ELockerSection::Accessories)
		{
			Looks::PutOn(Look.HeadItems[0], EWardrobe::HeadItem, "Crown");
			Looks::PutOn(Look.FaceItems[0], EWardrobe::FaceItem, "Sunglasses");
		}
	}

	TSharedRef<STextBlock> Words(const TAttribute<FText>& Text, int32 Size, const FLinearColor& Tint = StickerLook::Ink)
	{
		return SNew(STextBlock).Text(Text).Font(LockerLook::Font(Size)).ColorAndOpacity(Tint);
	}
}

namespace
{
	/** How far apart the first two fingers are. */
	double SpreadOf(const TMap<int32, FVector2D>& Fingers)
	{
		TArray<FVector2D> At;
		Fingers.GenerateValueArray(At);
		return FVector2D::Distance(At[0], At[1]);
	}
}

int32 SLocker::CountTabs(ELockerSection Section)
{
	return TabsIn(Section).Num();
}

void SLocker::Construct(const FArguments& Args)
{
	Sizes = &FLockerSizes::For(Args._Thumbs);
	Session = Args._Session;
	Save.Reset(Args._Save);
	OnView = Args._OnView;
	OnTurn = Args._OnTurn;
	OnZoom = Args._OnZoom;
	OnSpin = Args._OnSpin;
	OnBought = Args._OnBought;
	OnClosed = Args._OnClosed;
	Controls = MakeShared<FLockerControls>(Session.ToSharedRef(), Save->Wallet, Args._Pictures, *Sizes);

	const float Margin = Sizes->Margin;
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			Fit(SNew(SOverlay)
				+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Fill).Padding(Margin)
				[
					SNew(SBox).WidthOverride(Sizes->RailWidth)[MakeRail()]
				]
				+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Fill).Padding(Margin * 1.6f + Sizes->RailWidth, Margin, 0.f, Margin)
				[
					MakeTools()
				]
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0.f, Margin + 4.f, Margin + Sizes->PanelWidth + PurseGap, 0.f)
				[
					SNew(SCoins).Coins_Lambda([this]() { return Save->Wallet.GetCoins(); }).FontSize(Sizes->PurseText).Plate(true).Visibility(EVisibility::HitTestInvisible)
				]
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Fill).Padding(0.f, Margin, Margin, Margin + Sizes->ExitHeight + ExitGap)
				[
					SNew(SBox).WidthOverride(Sizes->PanelWidth)
					[
						LockerLook::Panel(LockerLook::Gold, FMargin(20.f, 18.f, 8.f, 14.f), SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()[SAssignNew(Tabs, SBox)]
							+ SVerticalBox::Slot().FillHeight(1.f)[SAssignNew(Page, SScrollBox).ScrollBarThickness(FVector2D(9.0, 9.0))])
					]
				]
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(Margin)
				[
					SNew(SBox).WidthOverride(Sizes->PanelWidth).HeightOverride(Sizes->ExitHeight)[MakeExits()]
				])
		]
		+ SOverlay::Slot()
		[
			MakeQuestion()
		]
	];
	Open(ELockerSection::Face);
}

TSharedRef<SWidget> SLocker::Fit(const TSharedRef<SWidget>& Layout) const
{
	if (!Sizes->bThumbs)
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

TSharedRef<SWidget> SLocker::MakeRail()
{
	FPlatePaint Paint;
	Paint.Fill = LockerLook::Blue;
	Paint.Hovered = StickerLook::Hex(0x58AAFF);
	Paint.Edge = FLinearColor::Transparent;
	Paint.PickedEdge = FLinearColor::White;
	Paint.Radius = 24.f;

	const TSharedRef<SVerticalBox> Buttons = SNew(SVerticalBox);
	for (const FSectionInfo& Info : Sections())
	{
		const ELockerSection Which = Info.Section;
		const FName Name(FString::Printf(TEXT("Section.%s"), Info.Id));
		const TSharedRef<SWidget> Button = SNew(SPlate)
			.Paint(Paint)
			.Padding(FMargin(0.f, 8.f))
			.Picked_Lambda([this, Which]() { return Section == Which; })
			.OnChosen_Lambda([this, Which]() { Open(Which); })
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					Controls->Picture(Name, Info.Of, [Which](FAppearance& Look) { Pose(Which, Look); }, Sizes->SectionPicture)
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 3.f, 0.f, 0.f)
				[
					SNew(STextBlock).Text(Info.Name).Font(LockerLook::Font(Sizes->SectionText)).ColorAndOpacity_Lambda([this, Which]() { return FSlateColor(Section == Which ? StickerLook::Ink : FLinearColor::White); })
				]
			];
		Controls->Remember(Name, Button);
		Buttons->AddSlot().FillHeight(1.f).Padding(0.f, 5.f)[Button];
	}
	return LockerLook::Panel(LockerLook::Blue, FMargin(9.f, 9.f), Buttons);
}

TSharedRef<SWidget> SLocker::MakeTools()
{
	const auto Tool = [this](FName Name, const TAttribute<FText>& Label, TFunction<void()> Do, TAttribute<bool> bEnabled = true, TAttribute<bool> bPicked = false)
	{
		return SNew(SBox).Padding(FMargin(0.f, 0.f, 10.f, 0.f))
			[
				Controls->Action(Name, Label, FSimpleDelegate::CreateLambda([this, Do]() { AskedAbout = NAME_None; Do(); }), bPicked, bEnabled)
			];
	};
	return SNew(SVerticalBox)
		.Visibility(EVisibility::SelfHitTestInvisible)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(8.f, 4.f, 0.f, 0.f)
		[
			SNew(SBox).Visibility(EVisibility::HitTestInvisible)[StickerLook::Lettering(LOCTEXT("Locker", "Locker"), 54, FLinearColor::White)]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 14.f, 0.f, 0.f)
		[
			Tool("Spin", TAttribute<FText>::CreateLambda([this]() { return bSpinning ? LOCTEXT("SpinOn", "Spin: On") : LOCTEXT("SpinOff", "Spin: Off"); }), [this]()
			{
				bSpinning = !bSpinning;
				OnSpin.ExecuteIfBound(bSpinning);
			}, true, TAttribute<bool>::CreateLambda([this]() { return bSpinning; }))
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNullWidget::NullWidget
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 0.f, 0.f, 14.f)
		[
			MakeBuyButton()
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[Tool("Undo", LOCTEXT("Undo", "Undo"), [this]() { Session->Undo(); }, TAttribute<bool>::CreateLambda([this]() { return Session->CanUndo(); }))]
			+ SHorizontalBox::Slot().AutoWidth()[Tool("Redo", LOCTEXT("Redo", "Redo"), [this]() { Session->Redo(); }, TAttribute<bool>::CreateLambda([this]() { return Session->CanRedo(); }))]
			+ SHorizontalBox::Slot().AutoWidth()[Tool("Randomize", LOCTEXT("Randomize", "Randomize"), [this]()
			{
				FRandomStream Dice(FPlatformTime::Cycles());
				Session->Change([this, &Dice](FAppearance& Look) { Look = Looks::Random(Dice, &Save->Wallet); });
			})]
			+ SHorizontalBox::Slot().AutoWidth()[Tool("Reset", LOCTEXT("Reset", "Reset"), [this]() { Session->Change([](FAppearance& Look) { Look = Looks::Default(EFootballTeam::Home); }); })]
		];
}

TSharedRef<SWidget> SLocker::MakeBuyButton()
{
	FPlatePaint Paint;
	Paint.Fill = LockerLook::Gold;
	Paint.Hovered = LockerLook::PaleGold;
	Paint.Edge = Paint.PickedEdge = StickerLook::Ink;
	Paint.EdgeWidth = 5.f;
	Paint.Radius = Sizes->ActionHeight * 0.5f;

	const auto Label = [this]()
	{
		const TArray<FWardrobePick> Wanted = GetWanted();
		const FText What = Describe(Wanted);
		return !CanAfford() ? FText::Format(LOCTEXT("CannotAfford", "Not Enough for {0}"), What)
			: AskedAbout == SureToBuy() ? FText::Format(LOCTEXT("BuySure", "Sure? Buy {0}"), What)
			: FText::Format(LOCTEXT("Buy", "Buy {0}"), What);
	};
	const TSharedRef<SWidget> Button = SNew(SPlate)
		.Paint(Paint)
		.Padding(FMargin(Sizes->ActionPadding, 0.f))
		.IsEnabled_Lambda([this]() { return CanAfford(); })
		.OnChosen_Lambda([this]()
		{
			if (IsSure(SureToBuy()))
			{
				Buy();
			}
		})
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(TAttribute<FText>::CreateLambda(Label), Sizes->RowText)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Sizes->ActionPadding * 0.7f, 0.f, 0.f, 0.f)
			[
				SNew(SCoins).Coins_Lambda([this]() { return Save->Wallet.PriceOf(GetWanted()); }).FontSize(Sizes->RowText)
			]
		];
	Controls->Remember("Buy", Button);
	return SNew(SBox)
		.HeightOverride(Sizes->ActionHeight * 1.2f)
		.Visibility_Lambda([this]() { return GetWanted().IsEmpty() ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible; })
		[
			Button
		];
}

TArray<FWardrobePick> SLocker::GetWanted() const
{
	return Save->Wallet.Missing(Session->Get());
}

bool SLocker::CanAfford() const
{
	return Save->Wallet.PriceOf(GetWanted()) <= Save->Wallet.GetCoins();
}

FText SLocker::Describe(const TArray<FWardrobePick>& Wanted)
{
	return Wanted.Num() == 1 ? Wardrobe::Find(Wanted[0].Kind, Wanted[0].Id)->Name : FText::Format(LOCTEXT("BuyThings", "{0} Things"), Wanted.Num());
}

bool SLocker::Buy()
{
	const FWallet Before = Save->Wallet;
	if (!Save->Wallet.Buy(GetWanted()))
	{
		return false;
	}
	if (!Save->Store())
	{
		Save->Wallet = Before;
		Ask(LOCTEXT("BuyFailed", "That could not be saved, so nothing has been bought.\nIs the disk full? Try again?"));
		return false;
	}
	OnBought.ExecuteIfBound();
	return true;
}

TSharedRef<SWidget> SLocker::MakeExits()
{
	using StickerLook::Hex;
	const FStickerPaint Red = {Hex(0xFF6A5C), Hex(0xE23A34), Hex(0xA81E22), FLinearColor::White};
	const FStickerPaint Green = {Hex(0x7BE04A), Hex(0x35B52F), Hex(0x1C7F22), FLinearColor::White};

	const TSharedRef<SWidget> Leave = SNew(SStickerButton).Label(LOCTEXT("LockerExit", "Exit")).Paint(Red).FontSize(Sizes->ExitText).Sound(EMenuSound::Back).OnChosen_Lambda([this]() { Exit(); });
	const TSharedRef<SWidget> Keep = SNew(SStickerButton).Label(LOCTEXT("LockerSave", "Save & Exit")).Paint(Green).FontSize(Sizes->ExitText).OnChosen_Lambda([this]() { SaveAndExit(); });
	Controls->Remember("Exit", Leave);
	Controls->Remember("Save", Keep);
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[Leave]
		+ SHorizontalBox::Slot().FillWidth(1.75f).Padding(ExitGap, 0.f, 0.f, 0.f)[Keep];
}

TSharedRef<SWidget> SLocker::MakeQuestion()
{
	static const FSlateColorBrush Shade(StickerLook::Ink.CopyWithNewOpacity(0.55f));

	const auto Answer = [this](FName Name, const FText& Label, TFunction<void()> Do, TFunction<bool()> IsNeeded, TAttribute<bool> bEnabled = true)
	{
		return SNew(SBox).Padding(FMargin(6.f, 0.f))
			.Visibility_Lambda([IsNeeded]() { return IsNeeded() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			[
				Controls->Action(Name, Label, FSimpleDelegate::CreateLambda([this, Do]()
				{
					Question = FText::GetEmpty();
					Do();
				}), false, bEnabled)
			];
	};
	const auto IsAboutPaying = [this]() { return bAskingToPay; };
	const auto IsAboutSaving = [this]() { return !bAskingToPay; };
	const auto IsAlways = []() { return true; };
	return SNew(SBorder)
		.BorderImage(&Shade)
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		.OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })
		.Visibility_Lambda([this]() { return Question.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
		[
			Fit(SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				LockerLook::Panel(LockerLook::Gold, FMargin(46.f, 34.f), SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 26.f)
					[
						SNew(STextBlock).Text_Lambda([this]() { return Question; }).Font(LockerLook::Font(Sizes->QuestionText)).ColorAndOpacity(StickerLook::Ink).Justification(ETextJustify::Center)
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()[Answer("Question.Save", LOCTEXT("QuestionSave", "Save"), [this]() { SaveAndExit(); }, IsAboutSaving)]
						+ SHorizontalBox::Slot().AutoWidth()[Answer("Question.Discard", LOCTEXT("QuestionDiscard", "Don't Save"), [this]() { OnClosed.ExecuteIfBound(); }, IsAboutSaving)]
						+ SHorizontalBox::Slot().AutoWidth()[Answer("Question.Buy", LOCTEXT("QuestionBuy", "Buy"), [this]()
						{
							if (Buy())
							{
								SaveAndExit();
							}
						}, IsAboutPaying, TAttribute<bool>::CreateLambda([this]() { return CanAfford(); }))]
						+ SHorizontalBox::Slot().AutoWidth()[Answer("Question.TakeOff", LOCTEXT("QuestionTakeOff", "Take Off"), [this]()
						{
							Session->Change([this](FAppearance& Look) { Save->Wallet.TakeBack(Look); });
							SaveAndExit();
						}, IsAboutPaying)]
						+ SHorizontalBox::Slot().AutoWidth()[Answer("Question.Stay", LOCTEXT("QuestionStay", "Keep Editing"), []() {}, IsAlways)]
					])
			])
		];
}

TSharedRef<SWidget> SLocker::MakeTabs()
{
	const TArray<FTab> All = TabsIn(Section);
	if (All.Num() < 2)
	{
		return SNullWidget::NullWidget;
	}
	const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(Sizes->PageWidth).InnerSlotPadding(FVector2D(8.0, 8.0));
	for (int32 Index = 0; Index < All.Num(); ++Index)
	{
		Row->AddSlot()
		[
			Controls->Action(FName(FString::Printf(TEXT("Tab.%d"), Index)), All[Index].Name,
				FSimpleDelegate::CreateLambda([this, Index]() { Open(Section, Index); }),
				TAttribute<bool>::CreateLambda([this, Index]() { return Tab == Index; }))
		];
	}
	return SNew(SBox).Padding(FMargin(0.f, 0.f, 0.f, 14.f))[Row];
}

void SLocker::Open(ELockerSection NewSection, int32 NewTab)
{
	const bool bSamePage = bOpened && Section == NewSection && Tab == NewTab;
	bOpened = true;
	const float Scrolled = bSamePage ? Page->GetScrollOffset() : 0.f;
	Section = NewSection;
	Tab = FMath::Clamp(NewTab, 0, CountTabs(NewSection) - 1);
	Message = FText::GetEmpty();
	AskedAbout = NAME_None;
	Session->FinishStep();
	Tabs->SetContent(MakeTabs());

	const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	Controls->BeginPage(Rows);
	switch (Section)
	{
	case ELockerSection::Face: BuildFace(); break;
	case ELockerSection::Body: BuildBody(); break;
	case ELockerSection::Hair: BuildHair(); break;
	case ELockerSection::Accessories: BuildAccessories(); break;
	case ELockerSection::Kit: BuildKit(); break;
	case ELockerSection::Presets: BuildPresets(); break;
	}
	Page->ClearChildren();
	Page->AddSlot().Padding(0.f, 0.f, 8.f, 0.f)[Rows];
	Page->SetScrollOffset(Scrolled);
	if (!bSamePage)
	{
		OnView.ExecuteIfBound(TabsIn(Section)[Tab].View);
	}
}

void SLocker::BuildFace()
{
	struct FFacePage
	{
		EWardrobe Kind;
		FFacePart FAppearance::*Part;
		FText Heading;
		FText Colour;

		/** Empty if it only has the one. */
		FText Second;

		/** What the slider that spreads a pair apart is called, or stretches a nose. Empty for none. */
		FText Spacing;
		ESwatches Swatches;
	};
	const FText Apart = LOCTEXT("FitApart", "Spacing");
	const FFacePage Pages[] = {
		{EWardrobe::Eyes, &FAppearance::Eyes, LOCTEXT("EyeStyle", "Eye Style"), LOCTEXT("EyeLine", "Eye Colour"), LOCTEXT("EyeIris", "Iris"), Apart, ESwatches::Any},
		{EWardrobe::Brows, &FAppearance::Brows, LOCTEXT("BrowStyle", "Brow Style"), LOCTEXT("BrowColour", "Brow Colour"), FText(), Apart, ESwatches::Hair},
		{EWardrobe::Nose, &FAppearance::Nose, LOCTEXT("NoseStyle", "Nose Style"), FText(), FText(), LOCTEXT("FitLength", "Length"), ESwatches::Any},
		{EWardrobe::Mouth, &FAppearance::Mouth, LOCTEXT("MouthStyle", "Mouth Style"), LOCTEXT("MouthLine", "Lip Colour"), LOCTEXT("MouthInside", "Tongue"), FText(), ESwatches::Any},
		{EWardrobe::Cheeks, &FAppearance::Cheeks, LOCTEXT("CheekStyle", "Cheek Style"), LOCTEXT("CheekColour", "Cheek Colour"), FText(), Apart, ESwatches::Any}};

	const FFacePage& Shown = Pages[Tab];
	const TLookPart<FFacePart> Part = [Which = Shown.Part](FAppearance& Look) -> FFacePart& { return Look.*Which; };
	const auto IsOn = [this, Which = Shown.Part]() { return !(Session->Get().*Which).Style.IsNone(); };

	Controls->Heading(Shown.Heading);
	Controls->Cards(Shown.Kind, [Part](FAppearance& Look) -> FName& { return Part(Look).Style; });
	if (!Shown.Colour.IsEmpty())
	{
		Controls->Heading(LOCTEXT("Colours", "Colours"), IsOn);
		Controls->Colour(Shown.Colour, [Part](FAppearance& Look) -> FColor& { return Part(Look).Colour; }, Shown.Swatches, false, IsOn);
	}
	if (!Shown.Second.IsEmpty())
	{
		Controls->Colour(Shown.Second, [Part](FAppearance& Look) -> FColor& { return Part(Look).Second; }, Shown.Swatches, false, IsOn);
	}
	Controls->Heading(LOCTEXT("Shape", "Shape"), IsOn);
	Controls->FaceFit(Part, Shown.Kind != EWardrobe::Mouth && Shown.Kind != EWardrobe::Nose, Shown.Spacing, IsOn);
}

void SLocker::BuildBody()
{
	Controls->Heading(LOCTEXT("Skin", "Skin"));
	Controls->Colour(LOCTEXT("SkinColour", "Skin Colour"), [](FAppearance& Look) -> FColor& { return Look.Skin; }, ESwatches::Skin, true);
	Controls->Heading(LOCTEXT("Shape", "Shape"));
	Controls->Slider(LOCTEXT("Height", "Height"), [](FAppearance& Look) -> float& { return Look.Height; });
	Controls->Slider(LOCTEXT("Build", "Build"), [](FAppearance& Look) -> float& { return Look.Build; });
	Controls->Heading(LOCTEXT("HeadShape", "Head Shape"));
	Controls->Cards(EWardrobe::Jaw, [](FAppearance& Look) -> FName& { return Look.Jaw; });
	Controls->Heading(LOCTEXT("Ears", "Ears"));
	Controls->Cards(EWardrobe::Ears, [](FAppearance& Look) -> FName& { return Look.Ears; });
}

void SLocker::BuildHair()
{
	if (Tab == 1)
	{
		Controls->Heading(LOCTEXT("BeardStyle", "Facial Hair"));
		Controls->Cards(EWardrobe::Beard, [](FAppearance& Look) -> FName& { return Look.Beard; });
		Controls->Heading(LOCTEXT("Colours", "Colours"));
		Controls->Colour(LOCTEXT("BeardColour", "Colour"), [](FAppearance& Look) -> FColor& { return Look.BeardColour; }, ESwatches::Hair, true);
		return;
	}
	const auto Fades = [this]() { return Session->Get().bHairFades; };
	Controls->Heading(LOCTEXT("HairStyle", "Hair Style"));
	Controls->Cards(EWardrobe::Hair, [](FAppearance& Look) -> FName& { return Look.Hair; });
	Controls->Toggle(LOCTEXT("Flip", "Flip"), [](FAppearance& Look) -> bool& { return Look.bFlipHair; });
	Controls->Heading(LOCTEXT("Colours", "Colours"));
	Controls->Colour(LOCTEXT("HairColour", "Colour"), [](FAppearance& Look) -> FColor& { return Look.HairColour; }, ESwatches::Hair, true);
	Controls->Toggle(LOCTEXT("TwoTone", "Fade to a Second Colour"), [](FAppearance& Look) -> bool& { return Look.bHairFades; });
	Controls->Colour(LOCTEXT("HairTips", "Tips"), [](FAppearance& Look) -> FColor& { return Look.HairTips; }, ESwatches::Hair, false, Fades);
	Controls->Slider(LOCTEXT("FadeAt", "Fade Position"), [](FAppearance& Look) -> float& { return Look.FadeAt; }, 0.f, 1.f, Fades);
	Controls->Slider(LOCTEXT("FadeSoftness", "Fade Softness"), [](FAppearance& Look) -> float& { return Look.FadeSoftness; }, 0.f, 1.f, Fades);
}

void SLocker::BuildAccessories()
{
	const EWardrobe Kinds[] = {EWardrobe::HeadItem, EWardrobe::FaceItem, EWardrobe::BodyItem};
	const EWardrobe Kind = Kinds[Tab];
	const int32 Which = Slots[Tab];
	const TLookPart<FWornItem> Slot = [Place = Tab, Which](FAppearance& Look) -> FWornItem& { return (Place == 0 ? Look.HeadItems : Place == 1 ? Look.FaceItems : Look.BodyItems)[Which]; };
	const auto Item = [this, Slot, Kind]() { return Wardrobe::Find(Kind, Slot(const_cast<FAppearance&>(Session->Get())).Item); };

	// Three of each can be worn at once, one to a slot.
	const TSharedRef<SHorizontalBox> Choice = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Words(LOCTEXT("Slot", "Slot"), Sizes->RowText)];
	for (int32 Index = 0; Index < FAppearance::SlotCount; ++Index)
	{
		Choice->AddSlot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
		[
			Controls->Action(FName(FString::Printf(TEXT("Slot.%d"), Index)), FText::AsNumber(Index + 1), FSimpleDelegate::CreateLambda([this, Index]()
			{
				Slots[Tab] = Index;
				Open(Section, Tab);
			}), Index == Which)
		];
	}
	Controls->Row(Choice);

	Controls->ItemCards(Kind, Slot, [this, Kind](FName Chosen)
	{
		if (const FWardrobeItem* Known = Wardrobe::Find(Kind, Chosen); Known && Kind == EWardrobe::BodyItem)
		{
			OnView.ExecuteIfBound(Known->bOnBack ? EStageView::Behind : EStageView::Whole);
		}
	});
	const auto IsOn = [Item]() { return Item() != nullptr; };
	Controls->Heading(LOCTEXT("Colours", "Colours"), IsOn);
	Controls->Colour(LOCTEXT("FirstColour", "Colour 1"), [Slot](FAppearance& Look) -> FColor& { return Slot(Look).First; }, ESwatches::Any, false, IsOn);
	Controls->Colour(LOCTEXT("SecondColour", "Colour 2"), [Slot](FAppearance& Look) -> FColor& { return Slot(Look).Second; }, ESwatches::Any, false, [Item]() { return Item() && Item()->Colours.Num() > 1; });
	Controls->Heading(LOCTEXT("Shape", "Shape"), IsOn);
	Controls->Toggle(LOCTEXT("Flip", "Flip"), [Slot](FAppearance& Look) -> bool& { return Slot(Look).bFlip; }, IsOn);
	if (Kind == EWardrobe::HeadItem)
	{
		Controls->Toggle(LOCTEXT("HideHair", "Hide Hair"), [Slot](FAppearance& Look) -> bool& { return Slot(Look).bHideHair; }, IsOn);
	}
	Controls->ItemFit(Slot, IsOn);
}

void SLocker::BuildKit()
{
	const FText Colours = LOCTEXT("Colours", "Colours");
	const auto Paint = [this](const FText& Label, FColor FAppearance::*Which, TFunction<bool()> IsNeeded = nullptr)
	{
		Controls->Colour(Label, [Which](FAppearance& Look) -> FColor& { return Look.*Which; }, ESwatches::Any, false, MoveTemp(IsNeeded));
	};
	const FAppearance& Look = Session->Get();
	switch (Tab)
	{
	case 0:
		Controls->Heading(LOCTEXT("Number", "Number"));
		Controls->Number(LOCTEXT("ShirtNumber", "Shirt Number"), [](FAppearance& Changed) -> int32& { return Changed.Number; }, FAppearance::HighestNumber);
		Controls->Toggle(LOCTEXT("NumberFront", "On the Front Too"), [](FAppearance& Changed) -> bool& { return Changed.bNumberOnFront; });
		Controls->Heading(Colours);
		Paint(LOCTEXT("ShirtMain", "Shirt"), &FAppearance::ShirtColour);
		Paint(LOCTEXT("ShirtSecond", "Pattern"), &FAppearance::ShirtSecond, [&Look]() { return Look.Pattern != Wardrobe::Items(EWardrobe::Pattern)[0].Id; });
		Paint(LOCTEXT("ShirtTrim", "Collar and Cuffs"), &FAppearance::ShirtTrim);
		Paint(LOCTEXT("NumberColour", "Number"), &FAppearance::NumberColour);
		Controls->Heading(LOCTEXT("Pattern", "Pattern"));
		Controls->Cards(EWardrobe::Pattern, [](FAppearance& Changed) -> FName& { return Changed.Pattern; });
		Controls->Heading(LOCTEXT("Sleeves", "Sleeves"));
		Controls->Cards(EWardrobe::Shirt, [](FAppearance& Changed) -> FName& { return Changed.Shirt; });
		break;
	case 1:
		Controls->Heading(LOCTEXT("ShortsCut", "Length"));
		Controls->Cards(EWardrobe::Shorts, [](FAppearance& Changed) -> FName& { return Changed.Shorts; });
		Controls->Heading(Colours);
		Paint(LOCTEXT("ShortsColour", "Shorts"), &FAppearance::ShortsColour);
		Controls->Toggle(LOCTEXT("ShortsStriped", "Side Stripe"), [](FAppearance& Changed) -> bool& { return Changed.bShortsStripe; });
		Paint(LOCTEXT("ShortsStripe", "Stripe"), &FAppearance::ShortsStripe, [&Look]() { return Look.bShortsStripe; });
		break;
	case 2:
	{
		const auto HasSocks = [&Look]() { return !Look.Socks.IsNone(); };
		Controls->Heading(LOCTEXT("SockCut", "Length"));
		Controls->Cards(EWardrobe::Socks, [](FAppearance& Changed) -> FName& { return Changed.Socks; });
		Controls->Sides(LOCTEXT("SocksOn", "Worn On"), [](FAppearance& Changed) -> ESides& { return Changed.SocksOn; }, HasSocks);
		Controls->Heading(Colours, HasSocks);
		Paint(LOCTEXT("SockLeft", "Left Sock"), &FAppearance::SockLeft, HasSocks);
		Paint(LOCTEXT("SockRight", "Right Sock"), &FAppearance::SockRight, HasSocks);
		Paint(LOCTEXT("SockTrim", "Tops"), &FAppearance::SockTrim, HasSocks);
		break;
	}
	case 3:
		Controls->Heading(LOCTEXT("BootStyle", "Style"));
		Controls->Cards(EWardrobe::Boots, [](FAppearance& Changed) -> FName& { return Changed.Boots; });
		Controls->Heading(Colours);
		Paint(LOCTEXT("BootLeft", "Left Boot"), &FAppearance::BootLeft);
		Paint(LOCTEXT("BootRight", "Right Boot"), &FAppearance::BootRight);
		Paint(LOCTEXT("BootTrim", "Laces"), &FAppearance::BootTrim);
		Paint(LOCTEXT("Soles", "Soles"), &FAppearance::Soles);
		break;
	default:
	{
		const auto HasGloves = [&Look]() { return Look.bGloves; };
		const auto HasKnees = [&Look]() { return !Look.Knees.IsNone(); };
		Controls->Heading(LOCTEXT("Knees", "Knees"));
		Controls->Cards(EWardrobe::Knees, [](FAppearance& Changed) -> FName& { return Changed.Knees; });
		Controls->Sides(LOCTEXT("KneesOn", "Worn On"), [](FAppearance& Changed) -> ESides& { return Changed.KneesOn; }, HasKnees);
		Paint(LOCTEXT("KneeColour", "Colour"), &FAppearance::KneeColour, HasKnees);
		Controls->Heading(LOCTEXT("GlovesAndArmband", "Gloves and Armband"));
		Controls->ExtraCards();
		Paint(LOCTEXT("GloveColour", "Gloves"), &FAppearance::GloveColour, HasGloves);
		Paint(LOCTEXT("GloveTrim", "Cuffs"), &FAppearance::GloveTrim, HasGloves);
		Paint(LOCTEXT("ArmbandColour", "Armband"), &FAppearance::ArmbandColour, [&Look]() { return Look.bArmband; });
		break;
	}
	}
}

TSharedRef<SWidget> SLocker::MakePresetCard(int32 Index)
{
	const float PictureSize = Sizes->PresetPicture;

	const FSavedLook& Slot = Save->Presets[Index];
	const FName Name(FString::Printf(TEXT("Preset.%d"), Index));
	FPlatePaint Paint;
	Paint.EdgeWidth = 5.f;
	const TSharedRef<SWidget> Made = SNew(SPlate)
		.Paint(Paint)
		.Padding(FMargin(12.f, 9.f))
		.Picked_Lambda([this, Index]() { return Preset == Index; })
		.OnChosen_Lambda([this, Index]() { Preset = Index; Message = FText::GetEmpty(); AskedAbout = NAME_None; })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).WidthOverride(PictureSize).HeightOverride(PictureSize).HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					Slot.bUsed ? Controls->Picture(Name, EPictureOf::Whole, [Kept = Slot.Look](FAppearance& Shown) { Shown = Kept; }, PictureSize)
						: StaticCastSharedRef<SWidget>(Words(LOCTEXT("EmptyPreset", "Empty"), Sizes->RowText, StickerLook::Ink.CopyWithNewOpacity(0.45f)))
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f, 0.f, 0.f)[Words(FText::AsNumber(Index + 1), Sizes->MessageText)]
		];
	Controls->Remember(Name, Made);
	return Made;
}

void SLocker::BuildPresets()
{
	constexpr int32 Across = 3;

	Controls->Heading(LOCTEXT("PresetSlots", "Your Looks"));
	const TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(0.f, 0.f, 8.f, 8.f));
	for (int32 Index = 0; Index < Save->Presets.Num(); ++Index)
	{
		Grid->AddSlot(Index % Across, Index / Across)[MakePresetCard(Index)];
	}

	const auto IsUsed = TAttribute<bool>::CreateLambda([this]() { return Save->Presets[Preset].bUsed; });
	const auto Store = [this](const FText& Done)
	{
		const bool bStored = Save->Store();
		Open(Section, Tab);
		Message = bStored ? Done : LOCTEXT("CannotSave", "That could not be saved. Is the disk full?");
	};
	const auto Keep = [this, Store]()
	{
		if (!Save->Presets[Preset].bUsed || IsSure("Preset.Keep"))
		{
			Save->Presets[Preset] = {true, Session->Get()};
			Store(GetWanted().IsEmpty() ? LOCTEXT("PresetKept", "Kept. Wear it again whenever you like.") : LOCTEXT("PresetWished", "Kept, for when you can buy all of it."));
		}
	};
	const auto Clear = [this, Store]()
	{
		if (IsSure("Preset.Clear"))
		{
			Save->Presets[Preset] = FSavedLook();
			Store(LOCTEXT("PresetCleared", "Cleared."));
		}
	};
	const auto Labelled = [this](FName Name, const FText& Label, const FText& Again) { return TAttribute<FText>::CreateLambda([this, Name, Label, Again]() { return AskedAbout == Name ? Again : Label; }); };

	// Above the cards, so that they are always in reach.
	const TSharedRef<SWrapBox> Buttons = SNew(SWrapBox).PreferredSize(Sizes->PageWidth).InnerSlotPadding(FVector2D(8.0, 8.0));
	Buttons->AddSlot()[Controls->Action("Preset.Wear", LOCTEXT("PresetWear", "Wear"), FSimpleDelegate::CreateLambda([this]()
	{
		AskedAbout = NAME_None;
		Session->Change([this](FAppearance& Look) { Look = Save->Presets[Preset].Look; });
	}), false, IsUsed)];
	Buttons->AddSlot()[Controls->Action("Preset.Keep", Labelled("Preset.Keep", LOCTEXT("PresetKeep", "Keep This Look"), LOCTEXT("PresetReplace", "Replace It?")), FSimpleDelegate::CreateLambda(Keep))];
	Buttons->AddSlot()[Controls->Action("Preset.Copy", LOCTEXT("PresetCopy", "Copy Code"), FSimpleDelegate::CreateLambda([this]()
	{
		AskedAbout = NAME_None;
		FPlatformApplicationMisc::ClipboardCopy(*LookCode::Write(Save->Presets[Preset].Look));
		Message = LOCTEXT("PresetCopied", "Code copied. Send it to a friend.");
	}), false, IsUsed)];
	Buttons->AddSlot()[Controls->Action("Preset.Clear", Labelled("Preset.Clear", LOCTEXT("PresetClear", "Clear"), LOCTEXT("PresetSure", "Sure?")), FSimpleDelegate::CreateLambda(Clear), false, IsUsed)];
	Controls->Row(Buttons);
	const TSharedRef<STextBlock> Said = Words(TAttribute<FText>::CreateLambda([this]() { return Message; }), Sizes->MessageText);
	Said->SetWrapTextAt(Sizes->PageWidth);
	Controls->Row(Said, [this]() { return !Message.IsEmpty(); });
	Controls->Row(SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Grid]);

	Controls->Heading(LOCTEXT("Codes", "Codes"));
	if (Sizes->bThumbs)
	{
		// Nobody is going to type one of these in on a phone.
		Controls->Row(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				Controls->Action("Code.Paste", LOCTEXT("CodePaste", "Paste a Friend's Code"), FSimpleDelegate::CreateLambda([this]()
				{
					FString Copied;
					FPlatformApplicationMisc::ClipboardPaste(Copied);
					UseCode(Copied);
					Page->ScrollToStart();
				}))
			]);
	}
	else
	{
		Controls->Row(MakeCodeBox());
	}
	Controls->Row(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			Controls->Action("Code.Mine", LOCTEXT("CodeMine", "Copy My Current Look"), FSimpleDelegate::CreateLambda([this]()
			{
				FPlatformApplicationMisc::ClipboardCopy(*LookCode::Write(Session->Get()));
				Message = LOCTEXT("PresetCopied", "Code copied. Send it to a friend.");
			}))
		]);
}

TSharedRef<SWidget> SLocker::MakeCodeBox()
{
	const TSharedRef<SEditableTextBox> Box = SNew(SEditableTextBox)
		.Style(&LockerLook::TextBox())
		.Font(LockerLook::Font(15))
		.HintText(LOCTEXT("CodeHint", "Paste a friend's code here"))
		.OnTextCommitted_Lambda([this](const FText& Text, ETextCommit::Type How)
		{
			if (How == ETextCommit::OnEnter)
			{
				UseCode(Text.ToString());
			}
		});
	Controls->Remember("Code", Box);
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)[Box]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			Controls->Action("Code.Use", LOCTEXT("CodeUse", "Use Code"), FSimpleDelegate::CreateLambda([this, Weak = TWeakPtr<SEditableTextBox>(Box)]()
			{
				if (const TSharedPtr<SEditableTextBox> Typed = Weak.Pin())
				{
					UseCode(Typed->GetText().ToString());
				}
			}))
		];
}

void SLocker::UseCode(const FString& Code)
{
	if (const TOptional<FAppearance> Read = LookCode::Read(Code))
	{
		Session->Change([&Read](FAppearance& Look) { Look = *Read; });
		const int32 Wanted = GetWanted().Num();
		Message = Wanted == 0 ? LOCTEXT("CodeUsed", "Looking good.")
			: FText::Format(LOCTEXT("CodeWanted", "Looking good. {0} {0}|plural(one=thing,other=things) in it you do not have yet."), Wanted);
	}
	else
	{
		Message = LOCTEXT("CodeBad", "That is not a whole code. Copy it again and make sure to get all of it.");
	}
}

bool SLocker::IsSure(FName About)
{
	const bool bSure = AskedAbout == About;
	AskedAbout = bSure ? NAME_None : About;
	return bSure;
}

void SLocker::Exit()
{
	if (Session->IsUnsaved())
	{
		Ask(LOCTEXT("QuestionUnsaved", "Save the changes to your look?"));
	}
	else
	{
		OnClosed.ExecuteIfBound();
	}
}

void SLocker::Ask(const FText& About, bool bToPay)
{
	Question = About;
	bAskingToPay = bToPay;
}

void SLocker::SaveAndExit()
{
	if (const TArray<FWardrobePick> Wanted = GetWanted(); !Wanted.IsEmpty())
	{
		const int32 Price = Save->Wallet.PriceOf(Wanted);
		const int32 Coins = Save->Wallet.GetCoins();
		Ask(Wanted.Num() == 1 ? FText::Format(LOCTEXT("QuestionBuyOne", "Not yours yet: {0}.\nThe price is {1} coins, and you have {2}."), Describe(Wanted), Price, Coins)
			: FText::Format(LOCTEXT("QuestionBuyMany", "{0} things here are not yours yet.\nTogether they cost {1} coins, and you have {2}."), Wanted.Num(), Price, Coins), true);
		return;
	}
	Save->Worn = Session->Get();
	if (!Save->Store())
	{
		Ask(LOCTEXT("QuestionFailed", "Your look could not be saved. Is the disk full? Try again?"));
		return;
	}
	Session->MarkSaved();
	OnClosed.ExecuteIfBound();
}

TSharedPtr<SWidget> SLocker::Find(FName Name) const
{
	return Controls->Find(Name);
}

void SLocker::Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime)
{
	SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
	Controls->Tick(CurrentTime);
}

FReply SLocker::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Gamepad_FaceButton_Right || Event.GetKey() == EKeys::Android_Back)
	{
		MenuSound::Play(EMenuSound::Back);
		if (Question.IsEmpty())
		{
			Exit();
		}
		else
		{
			Question = FText::GetEmpty();
		}
		return FReply::Handled();
	}
	if (Event.IsControlDown() && Question.IsEmpty() && (Event.GetKey() == EKeys::Z || Event.GetKey() == EKeys::Y))
	{
		if (Event.GetKey() == EKeys::Y || Event.IsShiftDown())
		{
			Session->Redo();
		}
		else
		{
			Session->Undo();
		}
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SLocker::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Event.IsTouchEvent())
	{
		Fingers.Add(Event.GetPointerIndex(), FVector2D(Event.GetScreenSpacePosition()));
	}
	return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this), EFocusCause::Mouse);
}

FReply SLocker::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	constexpr double DegreesPerPixel = -0.45;

	/** How much closer a notch of the mouse wheel goes. See AMainMenuStage::Zoom. */
	constexpr double PerNotch = 1.0 / 0.9;

	if (!HasMouseCapture())
	{
		return FReply::Unhandled();
	}
	if (FVector2D* Finger = Fingers.Find(Event.GetPointerIndex()); Finger && Fingers.Num() > 1)
	{
		const double Before = SpreadOf(Fingers);
		*Finger = FVector2D(Event.GetScreenSpacePosition());
		const double After = SpreadOf(Fingers);
		OnZoom.ExecuteIfBound(FMath::Loge(FMath::Max(1.0, After) / FMath::Max(1.0, Before)) / FMath::Loge(PerNotch));
		return FReply::Handled();
	}
	else if (Finger)
	{
		*Finger = FVector2D(Event.GetScreenSpacePosition());
	}
	OnTurn.ExecuteIfBound(Event.GetCursorDelta().X * DegreesPerPixel);
	return FReply::Handled();
}

FReply SLocker::OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	Fingers.Remove(Event.GetPointerIndex());
	return HasMouseCapture() ? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled();
}

void SLocker::OnMouseCaptureLost(const FCaptureLostEvent& Event)
{
	SCompoundWidget::OnMouseCaptureLost(Event);
	Fingers.Remove(Event.PointerIndex);
}

FReply SLocker::OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	OnZoom.ExecuteIfBound(Event.GetWheelDelta());
	return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
