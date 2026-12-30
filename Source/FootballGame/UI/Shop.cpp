#include "UI/Shop.h"
#include "Framework/Application/SlateApplication.h"
#include "Locker/LockerSave.h"
#include "Locker/LockerSession.h"
#include "Locker/Lookalikes.h"
#include "Locker/Wardrobe.h"
#include "UI/Coins.h"
#include "UI/LockerControls.h"
#include "UI/LockerWidgets.h"
#include "UI/StickerButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	constexpr float ButtonGap = 16.f;

	/** Between the coins and the panel. */
	constexpr float PurseGap = 22.f;

	FText NameOf(FName Id)
	{
		const FWardrobeItem* Person = Wardrobe::Find(EWardrobe::Lookalike, Id);
		return Person ? Person->Name : FText::GetEmpty();
	}
}

void SShop::Construct(const FArguments& Args)
{
	Sizes = &FLockerSizes::For(Args._Thumbs);
	Session = Args._Session;
	Save.Reset(Args._Save);
	OnTurn = Args._OnTurn;
	OnBought = Args._OnBought;
	OnClosed = Args._OnClosed;
	Controls = MakeShared<FLockerControls>(Session.ToSharedRef(), Save->Wallet, Args._Pictures, *Sizes);

	const float Margin = Sizes->Margin;
	const TSharedRef<SWidget> Cards = MakeCards();
	ChildSlot
	[
		LockerLook::FitScreen(*Sizes, SNew(SOverlay)
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(Margin + 8.f, Margin + 4.f, 0.f, 0.f)
			[
				SNew(SBox).Visibility(EVisibility::HitTestInvisible)[StickerLook::Lettering(LOCTEXT("ShopTitle", "Shop"), 54, FLinearColor::White)]
			]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0.f, Margin + 4.f, Margin + Sizes->PanelWidth + PurseGap, 0.f)
			[
				SNew(SCoins).Coins_Lambda([this]() { return Save->Wallet.GetCoins(); }).FontSize(Sizes->PurseText).Plate(true).Visibility(EVisibility::HitTestInvisible)
			]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Fill).Padding(0.f, Margin, Margin, Margin + Sizes->ExitHeight + ButtonGap)
			[
				SNew(SBox).WidthOverride(Sizes->PanelWidth)
				[
					LockerLook::Panel(LockerLook::Gold, FMargin(20.f, 18.f, 8.f, 14.f), Cards)
				]
			]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(Margin)
			[
				SNew(SBox).WidthOverride(Sizes->PanelWidth).HeightOverride(Sizes->ExitHeight)[MakeExits()]
			])
	];

	// So that there is always something to look at, and to press.
	const TConstArrayView<FWardrobeItem> People = Wardrobe::Items(EWardrobe::Lookalike);
	const int32 First = People.IndexOfByPredicate([this](const FWardrobeItem& Person) { return !Save->Wallet.Owns(EWardrobe::Lookalike, Person.Id); });
	Choose(People[FMath::Max(0, First)].Id);
}

TSharedRef<SWidget> SShop::MakeCards()
{
	/** Room for this many lines, so that the cards stay put whatever it says. */
	constexpr float Lines = 2.f;
	constexpr float LineHeight = 1.6f;

	const TSharedRef<SVerticalBox> Top = SNew(SVerticalBox);
	Controls->BeginPage(Top);
	Controls->Heading(LOCTEXT("LookalikesHeading", "Look Like a Star"));
	Controls->Row(SNew(SBox).HeightOverride(Sizes->MessageText * LineHeight * Lines)
		[
			SNew(STextBlock)
			.Text(this, &SShop::GetMessage)
			.Font(LockerLook::Font(Sizes->MessageText))
			.ColorAndOpacity(StickerLook::Ink)
			.WrapTextAt(Sizes->PageWidth)
		]);

	const TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(0.f, 0.f, 8.f, 8.f));
	int32 Index = 0;
	for (const FWardrobeItem& Person : Wardrobe::Items(EWardrobe::Lookalike))
	{
		Grid->AddSlot(Index % FLockerControls::LooksAcross, Index / FLockerControls::LooksAcross)[MakeCard(Person)];
		++Index;
	}
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Top]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SScrollBox).ScrollBarThickness(FVector2D(9.0, 9.0))
			+ SScrollBox::Slot().HAlign(HAlign_Left)[Grid]
		];
}

TSharedRef<SWidget> SShop::MakeCard(const FWardrobeItem& Person)
{
	static const FSlateRoundedBoxBrush YoursTag(StickerLook::Hex(0x35B52F), StickerLook::Ink, 3.f);

	const FName Id = Person.Id;
	const auto IsTheirs = [this, Id]() { return Save->Wallet.Owns(EWardrobe::Lookalike, Id); };
	const TSharedRef<SWidget> Picture = SNew(SOverlay)
		+ SOverlay::Slot()[Controls->Picture(Person.Key, EPictureOf::Bust, [Theirs = Lookalikes::LookOf(Id)](FAppearance& Shown) { Shown = Theirs; }, Sizes->PresetPicture)]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)
		[
			SNew(SCoins)
			.Coins_Lambda([this, Id]() { return Save->Wallet.PriceOf(EWardrobe::Lookalike, Id); })
			.FontSize(Sizes->MessageText)
			.Plate(true)
			.Visibility_Lambda([IsTheirs]() { return IsTheirs() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)
		[
			SNew(SBorder)
			.BorderImage(&YoursTag)
			.Padding(FMargin(Sizes->MessageText * 0.8f, Sizes->MessageText * 0.35f))
			.Visibility_Lambda([IsTheirs]() { return IsTheirs() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			[
				SNew(STextBlock).Text(LOCTEXT("ShopYours", "Yours")).Font(LockerLook::Font(Sizes->MessageText)).ColorAndOpacity(FLinearColor::White)
			]
		];
	return Controls->LookCard(Person.Key, Picture, Person.Name, TAttribute<bool>::CreateLambda([this, Id]() { return Chosen == Id; }), FSimpleDelegate::CreateSP(this, &SShop::Choose, Id));
}

TSharedRef<SWidget> SShop::MakeExits()
{
	using StickerLook::Hex;
	const FStickerPaint Blue = {Hex(0x2BA6FF), Hex(0x0A78DC), Hex(0x0A4E9E)};
	const FStickerPaint Gold = {Hex(0xFFDC1A), Hex(0xFFA800), Hex(0xF86800)};
	const FStickerPaint Green = {Hex(0x7BE04A), Hex(0x35B52F), Hex(0x1C7F22)};
	const FStickerPaint Grey = {Hex(0xA9B4C0), Hex(0x7F8B99), Hex(0x5A6572)};

	const TSharedRef<SOverlay> Offers = SNew(SOverlay);
	const auto Offer = [this, &Offers](EOffer Which, FName Name, const TAttribute<FText>& Label, const FStickerPaint& Paint, const FSimpleDelegate& OnChosen)
	{
		const TSharedRef<SWidget> Button = SNew(SStickerButton)
			.Label(Label)
			.Paint(Paint)
			.FontSize(Sizes->ExitText)
			.IsEnabled(OnChosen.IsBound())
			.OnChosen(OnChosen)
			.Visibility_Lambda([this, Which]() { return GetOffer() == Which ? EVisibility::Visible : EVisibility::Collapsed; });
		Controls->Remember(Name, Button);
		Offers->AddSlot()[Button];
	};
	Offer(EOffer::Buy, "Buy", TAttribute<FText>::CreateLambda([this]()
	{
		const FText Price = FText::AsNumber(Save->Wallet.PriceOf(EWardrobe::Lookalike, Chosen));
		return FText::Format(bAsked ? LOCTEXT("ShopSure", "Sure? Buy for {0}") : LOCTEXT("ShopBuy", "Buy for {0}"), Price);
	}), Gold, FSimpleDelegate::CreateSP(this, &SShop::Buy));
	Offer(EOffer::Short, "Short", LOCTEXT("ShopShort", "Not Enough Coins"), Grey, FSimpleDelegate());
	Offer(EOffer::Wear, "Wear", TAttribute<FText>::CreateLambda([this]() { return bAsked ? LOCTEXT("ShopReplace", "Wear It Anyway") : LOCTEXT("ShopWear", "Wear It"); }), Green, FSimpleDelegate::CreateSP(this, &SShop::Wear));
	Offer(EOffer::Worn, "Worn", LOCTEXT("ShopWorn", "Wearing It"), Grey, FSimpleDelegate());

	const TSharedRef<SWidget> Back = SNew(SStickerButton).Label(LOCTEXT("Back", "Back")).Paint(Blue).FontSize(Sizes->ExitText).Sound(EMenuSound::Back).OnChosen(OnClosed);
	Controls->Remember("Back", Back);
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f)[Back]
		+ SHorizontalBox::Slot().FillWidth(2.2f).Padding(ButtonGap, 0.f, 0.f, 0.f)[Offers];
}

SShop::EOffer SShop::GetOffer() const
{
	if (Save->Wallet.Owns(EWardrobe::Lookalike, Chosen))
	{
		return Save->Worn == Lookalikes::LookOf(Chosen) ? EOffer::Worn : EOffer::Wear;
	}
	return Save->Wallet.PriceOf(EWardrobe::Lookalike, Chosen) > Save->Wallet.GetCoins() ? EOffer::Short : EOffer::Buy;
}

FText SShop::GetMessage() const
{
	if (!Happened.IsEmpty())
	{
		return Happened;
	}
	switch (GetOffer())
	{
	case EOffer::Buy: return LOCTEXT("ShopAbout", "The whole look, and every piece of it for looks of your own.");
	case EOffer::Short: return FText::Format(LOCTEXT("ShopShortOf", "You need {0} more coins. Play matches to earn them."), Save->Wallet.PriceOf(EWardrobe::Lookalike, Chosen) - Save->Wallet.GetCoins());
	default: return FText::Format(LOCTEXT("ShopTheirs", "{0} is yours."), NameOf(Chosen));
	}
}

void SShop::Choose(FName Id)
{
	Chosen = Id;
	bAsked = false;
	Happened = FText::GetEmpty();
	Session->Change([Id](FAppearance& Look) { Look = Lookalikes::LookOf(Id); });
}

bool SShop::IsSure()
{
	bAsked = !bAsked;
	return !bAsked;
}

bool SShop::Store(const FText& Done)
{
	const bool bStored = Save->Store();
	Happened = bStored ? Done : LOCTEXT("ShopCannotSave", "That could not be saved, so nothing has changed. Is the disk full?");

	// The button that was pressed has made way for another.
	FSlateApplication::Get().SetKeyboardFocus(SharedThis(this));
	return bStored;
}

void SShop::Buy()
{
	if (!IsSure())
	{
		return;
	}
	const FWallet Wallet = Save->Wallet;
	const TArray<FSavedLook> Presets = Save->Presets;
	if (!Save->BuyLookalike(Chosen))
	{
		return;
	}
	if (Store(FText::Format(LOCTEXT("ShopBought", "{0} is yours! Find the look in Customize, under Presets."), NameOf(Chosen))))
	{
		OnBought.ExecuteIfBound();
		return;
	}
	Save->Wallet = Wallet;
	Save->Presets = Presets;
}

void SShop::Wear()
{
	if (!Save->IsKept(Save->Worn) && !IsSure())
	{
		Happened = LOCTEXT("ShopNotKept", "You will lose the look you have on now, unless you keep it in Customize first.");
		return;
	}
	bAsked = false;
	const FAppearance Before = Save->Worn;
	Save->Worn = Lookalikes::LookOf(Chosen);
	if (!Store(LOCTEXT("ShopNowWorn", "Looking good! That is how you will play from now on.")))
	{
		Save->Worn = Before;
	}
}

TSharedPtr<SWidget> SShop::Find(FName Name) const
{
	return Controls->Find(Name);
}

void SShop::Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime)
{
	SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
	Controls->Tick(CurrentTime);
}

FReply SShop::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Gamepad_FaceButton_Right || Event.GetKey() == EKeys::Android_Back)
	{
		MenuSound::Play(EMenuSound::Back);
		OnClosed.ExecuteIfBound();
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SShop::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this), EFocusCause::Mouse);
}

FReply SShop::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	/** As in the locker. */
	constexpr double DegreesPerPixel = -0.45;

	if (!HasMouseCapture())
	{
		return FReply::Unhandled();
	}
	OnTurn.ExecuteIfBound(Event.GetCursorDelta().X * DegreesPerPixel);
	return FReply::Handled();
}

FReply SShop::OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	return HasMouseCapture() ? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled();
}

#undef LOCTEXT_NAMESPACE
