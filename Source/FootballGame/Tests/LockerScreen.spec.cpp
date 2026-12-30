#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Core/JustFootballSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Locker/LockerSave.h"
#include "Locker/Lookalikes.h"
#include "Locker/LockerSession.h"
#include "Locker/Wardrobe.h"
#include "Match/FootballMatch.h"
#include "Match/Tutorial.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Player/FootballPlayerController.h"
#include "Player/Footballer.h"
#include "Player/FootballerAvatar.h"
#include "Tests/AutomationCommon.h"
#include "Tests/ScreenLayout.h"
#include "UI/Locker.h"
#include "UI/MainMenu.h"
#include "UI/MainMenuMode.h"
#include "UI/PictureBooth.h"
#include "UI/Shop.h"
#include "UnrealClient.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Text/STextBlock.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FLockerScreenSpec, "JustFootball.LockerScreen",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TSharedPtr<FLockerSession> Session;
	TStrongObjectPtr<ULockerSave> Save;
	TSharedPtr<SLocker> Locker;
	TArray<EStageView> Views;
	int32 Closed = 0;
	int32 Sales = 0;

	void Press(const TCHAR* Name)
	{
		const TSharedPtr<SWidget> Widget = Locker->Find(Name);
		if (TestTrue(FString::Printf(TEXT("%s is on the page"), Name), Widget.IsValid()))
		{
			const FKeyEvent Enter(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
			Widget->OnKeyDown(FGeometry(), Enter);
			Widget->OnKeyUp(FGeometry(), Enter);
		}
	}

	const FAppearance& Look() const { return Session->Get(); }

	/** Whether it can be seen, and pressed. */
	bool IsOffering(const TCHAR* Name)
	{
		const TSharedPtr<SWidget> Wanted = Locker->Find(Name);
		return ScreenLayout::Arrange(Locker.ToSharedRef(), FVector2D(1920.0, 1080.0)).ContainsByPredicate([&Wanted](const FArrangedWidget& Shown) { return Shown.Widget == Wanted; }) && Wanted->IsEnabled();
	}

	/** Shows every page in turn, with its sliders out. */
	void ForEachPage(TFunctionRef<void(const FString&)> Do)
	{
		for (int32 Section = 0; Section <= static_cast<int32>(ELockerSection::Presets); ++Section)
		{
			for (int32 Tab = 0; Tab < SLocker::CountTabs(static_cast<ELockerSection>(Section)); ++Tab)
			{
				Locker->Open(static_cast<ELockerSection>(Section), Tab);
				if (Section == static_cast<int32>(ELockerSection::Accessories))
				{
					Press(Tab == 0 ? TEXT("HeadItem.Cap") : Tab == 1 ? TEXT("FaceItem.Sunglasses") : TEXT("BodyItem.Wings"));
				}
				if ((Section == static_cast<int32>(ELockerSection::Face) && Tab < 4) || Section == static_cast<int32>(ELockerSection::Accessories))
				{
					Press(TEXT("Adjust"));
				}
				Do(FString::Printf(TEXT("page %d.%d"), Section, Tab));
			}
		}
	}

	/** Where a button is in a window of this size. */
	FSlateRect AreaOf(const TCHAR* Name, const FVector2D& Window)
	{
		const TSharedPtr<SWidget> Wanted = Locker->Find(Name);
		for (const FArrangedWidget& Shown : ScreenLayout::Arrange(Locker.ToSharedRef(), Window))
		{
			if (Shown.Widget == Wanted)
			{
				return Shown.Geometry.GetLayoutBoundingRect();
			}
		}
		AddError(FString::Printf(TEXT("%s is not showing"), Name));
		return FSlateRect();
	}
END_DEFINE_SPEC(FLockerScreenSpec)

void FLockerScreenSpec::Define()
{
	BeforeEach([this]()
	{
		UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0);
		Save.Reset(ULockerSave::Load());
		Session = MakeShared<FLockerSession>(Save->Worn);
		Views.Reset();
		Closed = 0;
		Sales = 0;
		SAssignNew(Locker, SLocker)
			.Session(Session)
			.Save(Save.Get())
			.OnView_Lambda([this](EStageView View) { Views.Add(View); })
			.OnBought_Lambda([this]() { ++Sales; })
			.OnClosed_Lambda([this]() { ++Closed; });
	});
	AfterEach([this]()
	{
		Locker.Reset();
		Session.Reset();
		Save.Reset();
		UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0);
	});

	It("has a card for everything in the wardrobe", [this]()
	{
		struct FPlace
		{
			EWardrobe Kind;
			const TCHAR* Name;
			ELockerSection Section;
			int32 Tab;
		};
		const FPlace Places[] = {
			{EWardrobe::Eyes, TEXT("Eyes"), ELockerSection::Face, 0}, {EWardrobe::Brows, TEXT("Brows"), ELockerSection::Face, 1}, {EWardrobe::Nose, TEXT("Nose"), ELockerSection::Face, 2},
			{EWardrobe::Mouth, TEXT("Mouth"), ELockerSection::Face, 3}, {EWardrobe::Cheeks, TEXT("Cheeks"), ELockerSection::Face, 4}, {EWardrobe::Jaw, TEXT("Jaw"), ELockerSection::Body, 0}, {EWardrobe::Ears, TEXT("Ears"), ELockerSection::Body, 0},
			{EWardrobe::Hair, TEXT("Hair"), ELockerSection::Hair, 0}, {EWardrobe::Beard, TEXT("Beard"), ELockerSection::Hair, 1}, {EWardrobe::HeadItem, TEXT("HeadItem"), ELockerSection::Accessories, 0},
			{EWardrobe::FaceItem, TEXT("FaceItem"), ELockerSection::Accessories, 1}, {EWardrobe::BodyItem, TEXT("BodyItem"), ELockerSection::Accessories, 2}, {EWardrobe::Pattern, TEXT("Pattern"), ELockerSection::Kit, 0},
			{EWardrobe::Shirt, TEXT("Shirt"), ELockerSection::Kit, 0}, {EWardrobe::Shorts, TEXT("Shorts"), ELockerSection::Kit, 1}, {EWardrobe::Socks, TEXT("Socks"), ELockerSection::Kit, 2}, {EWardrobe::Boots, TEXT("Boots"), ELockerSection::Kit, 3}, {EWardrobe::Knees, TEXT("Knees"), ELockerSection::Kit, 4}, {EWardrobe::Extra, TEXT("Extra"), ELockerSection::Kit, 4}};
		TestEqual("every kind has a page", UE_ARRAY_COUNT(Places), UE_ARRAY_COUNT(Wardrobe::Kinds));
		for (const FPlace& Place : Places)
		{
			Locker->Open(Place.Section, Place.Tab);
			for (const FWardrobeItem& Item : Wardrobe::Items(Place.Kind))
			{
				const FString Card = FString::Printf(TEXT("%s.%s"), Place.Name, *Item.Id.ToString());
				Press(*Card);
			}
			const FString None = FString::Printf(TEXT("%s.None"), Place.Name);
			TestEqual(None, Locker->Find(*None).IsValid(), Wardrobe::IsOptional(Place.Kind));
		}

		// Each of those was put on, and the last of each kind is still on.
		TestTrue("eyes", Look().Eyes.Style == Wardrobe::Items(EWardrobe::Eyes).Last().Id);
		TestTrue("hat", Look().HeadItems[0].Item == Wardrobe::Items(EWardrobe::HeadItem).Last().Id);
		TestTrue("knees", Look().Knees == Wardrobe::Items(EWardrobe::Knees).Last().Id);
		TestTrue("gloves and armband", Look().bGloves && Look().bArmband);
	});

	It("wears an accessory in each of the three slots", [this]()
	{
		Press(TEXT("Section.Accessories"));
		Press(TEXT("HeadItem.Cap"));
		Press(TEXT("Slot.1"));
		Press(TEXT("HeadItem.Halo"));
		Press(TEXT("Slot.2"));
		Press(TEXT("HeadItem.Horns"));
		Press(TEXT("Slot.1"));
		Press(TEXT("HeadItem.None"));
		TestTrue("first", Look().HeadItems[0].Item == FName("Cap"));
		TestTrue("second taken off again", Look().HeadItems[1].Item.IsNone());
		TestTrue("third", Look().HeadItems[2].Item == FName("Horns"));
	});

	It("keeps an accessory the way it was when its card is picked again", [this]()
	{
		Locker->Open(ELockerSection::Accessories);
		Press(TEXT("HeadItem.Cap"));
		Session->Change([](FAppearance& Changed) { Changed.HeadItems[0].Fit.Up = 0.5f; });
		Press(TEXT("HeadItem.Cap"));
		TestEqual("still moved", Look().HeadItems[0].Fit.Up, 0.5f);
	});

	It("shows the part that is being changed", [this]()
	{
		Locker->Open(ELockerSection::Kit, 3);
		TestTrue("boots", Views.Last() == EStageView::Legs);
		Locker->Open(ELockerSection::Accessories, 2);
		Press(TEXT("BodyItem.Wings"));
		TestTrue("wings from behind", Views.Last() == EStageView::Behind);
		Press(TEXT("BodyItem.Medal"));
		TestTrue("a medal from the front", Views.Last() == EStageView::Whole);
	});

	It("counts shirt numbers round from 0 to 99", [this]()
	{
		Locker->Open(ELockerSection::Kit);
		for (int32 Count = 0; Count < Looks::Default(EFootballTeam::Home).Number; ++Count)
		{
			Press(TEXT("Number.Down"));
		}
		TestEqual("lowest", Look().Number, 0);
		Press(TEXT("Number.Down"));
		TestEqual("round to the highest", Look().Number, 99);
		Press(TEXT("Number.Up10"));
		TestEqual("and back", Look().Number, 9);
	});

	It("undoes, redoes, randomizes and resets", [this]()
	{
		Press(TEXT("Randomize"));
		const FAppearance Rolled = Look();
		TestFalse("different", Rolled == Save->Worn);
		Press(TEXT("Undo"));
		TestTrue("undone", Look() == Save->Worn);
		Press(TEXT("Redo"));
		TestTrue("redone", Look() == Rolled);
		Press(TEXT("Reset"));
		TestTrue("reset", Look() == Looks::Default(EFootballTeam::Home));
	});

	It("closes straight away when nothing has changed", [this]()
	{
		Press(TEXT("Exit"));
		TestEqual("closed", Closed, 1);
	});

	It("asks before throwing changes away", [this]()
	{
		Press(TEXT("Randomize"));
		Press(TEXT("Exit"));
		TestEqual("still open", Closed, 0);
		Press(TEXT("Question.Stay"));
		TestEqual("still open", Closed, 0);
		Press(TEXT("Exit"));
		Press(TEXT("Question.Discard"));
		TestEqual("closed", Closed, 1);
		TestTrue("nothing was saved", ULockerSave::Load()->Worn == Looks::Default(EFootballTeam::Home));
	});

	It("saves on the way out", [this]()
	{
		Press(TEXT("Randomize"));
		const FAppearance Rolled = Look();
		Press(TEXT("Save"));
		TestEqual("closed", Closed, 1);
		TestTrue("saved", ULockerSave::Load()->Worn == Rolled);
	});

	It("keeps looks in presets, and checks before replacing or clearing one", [this]()
	{
		Press(TEXT("Randomize"));
		const FAppearance First = Look();
		Press(TEXT("Section.Presets"));
		Press(TEXT("Preset.2"));
		Press(TEXT("Preset.Keep"));
		TestTrue("kept on disk", ULockerSave::Load()->Presets[2].Look == First);

		Press(TEXT("Reset"));
		Press(TEXT("Preset.Keep"));
		TestTrue("not replaced yet", Save->Presets[2].Look == First);
		Press(TEXT("Preset.Wear"));
		TestTrue("worn again", Look() == First);

		Press(TEXT("Preset.Clear"));
		TestTrue("not cleared yet", Save->Presets[2].bUsed);
		Press(TEXT("Preset.Clear"));
		TestFalse("cleared", ULockerSave::Load()->Presets[2].bUsed);
	});

	It("wears a look from a code, and takes no notice of a bad one", [this]()
	{
		FRandomStream Dice(5);
		const FAppearance Friend = Looks::Random(Dice);
		Locker->Open(ELockerSection::Presets);
		const TSharedPtr<SEditableTextBox> Box = StaticCastSharedPtr<SEditableTextBox>(Locker->Find("Code"));
		Box->SetText(FText::FromString(LookCode::Write(Friend)));
		Press(TEXT("Code.Use"));
		TestTrue("worn", Look().Hair == Friend.Hair && Look().ShirtColour == Friend.ShirtColour);

		const FAppearance Before = Look();
		Box->SetText(FText::FromString(TEXT("not a code")));
		Press(TEXT("Code.Use"));
		TestTrue("unchanged", Look() == Before);
	});

	It("takes gloves off again when their card is pressed again", [this]()
	{
		Locker->Open(ELockerSection::Kit, 4);
		Press(TEXT("Extra.Gloves"));
		TestTrue("on", Look().bGloves);
		Press(TEXT("Extra.Gloves"));
		TestFalse("off", Look().bGloves);
	});

	Describe("buying", [this]()
	{
		const auto TryOn = [this](int32 Coins)
		{
			Save->Wallet.Earn(Coins);
			Locker->Open(ELockerSection::Accessories);
			Press(TEXT("HeadItem.Crown"));
		};
		const int32 Price = UJustFootballSettings::Get().Money.Best;

		It("is only offered for what is not theirs", [this, TryOn, Price]()
		{
			TestFalse("nothing to buy", IsOffering(TEXT("Buy")));
			TryOn(Price);
			TestTrue("it can be tried on", Look().HeadItems[0].Item == FName("Crown"));
			TestTrue("and bought", IsOffering(TEXT("Buy")));
			Press(TEXT("HeadItem.Cap"));
			TestFalse("caps are free", IsOffering(TEXT("Buy")));
		});

		It("asks whether they are sure, and keeps what was bought", [this, TryOn, Price]()
		{
			TryOn(Price + 70);
			Press(TEXT("Buy"));
			TestEqual("not yet", Save->Wallet.GetCoins(), Price + 70);
			Press(TEXT("Buy"));
			TestEqual("paid", Save->Wallet.GetCoins(), 70);
			TestEqual("sales", Sales, 1);
			TestFalse("not offered again", IsOffering(TEXT("Buy")));

			// Leaving without saving the look does not lose it.
			Press(TEXT("Exit"));
			Press(TEXT("Question.Discard"));
			const ULockerSave* Back = ULockerSave::Load();
			TestTrue("theirs", Back->Wallet.Owns(EWardrobe::HeadItem, "Crown"));
			TestEqual("coins on disk", Back->Wallet.GetCoins(), 70);
			TestTrue("not worn", Back->Worn.HeadItems[0].Item.IsNone());
		});

		It("asks again if something else has been put on since", [this, TryOn, Price]()
		{
			TryOn(Price * 2);
			Press(TEXT("Buy"));
			Press(TEXT("Slot.1"));
			Press(TEXT("HeadItem.Halo"));
			Press(TEXT("Buy"));
			TestEqual("nothing paid", Save->Wallet.GetCoins(), Price * 2);
			Press(TEXT("Buy"));
			TestEqual("both paid for", Save->Wallet.GetCoins(), 0);
		});

		It("cannot be done without the coins", [this, TryOn, Price]()
		{
			TryOn(Price - 1);
			TestFalse("cannot be pressed", IsOffering(TEXT("Buy")));
			Press(TEXT("Buy"));
			Press(TEXT("Buy"));
			TestEqual("nothing paid", Save->Wallet.GetCoins(), Price - 1);
			TestEqual("sales", Sales, 0);
		});

		It("comes up when they try to save, and buys on the way out", [this, TryOn, Price]()
		{
			TryOn(Price);
			Press(TEXT("Save"));
			TestEqual("still open", Closed, 0);
			TestTrue("asks", IsOffering(TEXT("Question.Buy")) && IsOffering(TEXT("Question.TakeOff")) && IsOffering(TEXT("Question.Stay")));
			TestFalse("instead of about saving", IsOffering(TEXT("Question.Save")) || IsOffering(TEXT("Question.Discard")));
			Press(TEXT("Question.Buy"));
			TestEqual("closed", Closed, 1);
			TestEqual("sales", Sales, 1);
			TestTrue("worn", ULockerSave::Load()->Worn.HeadItems[0].Item == FName("Crown"));
		});

		It("can be left, going out without the things", [this, TryOn, Price]()
		{
			TryOn(Price - 1);
			Session->Change([](FAppearance& Changed) { Changed.Number = 42; });
			Press(TEXT("Save"));
			TestFalse("cannot pay", IsOffering(TEXT("Question.Buy")));
			Press(TEXT("Question.TakeOff"));
			TestEqual("closed", Closed, 1);
			const ULockerSave* Back = ULockerSave::Load();
			TestTrue("no crown", Back->Worn.HeadItems[0].Item.IsNone());
			TestEqual("but the number", Back->Worn.Number, 42);
			TestEqual("nothing paid", Back->Wallet.GetCoins(), Price - 1);
		});

		It("still asks about saving on the way out by Exit", [this, TryOn, Price]()
		{
			TryOn(Price);
			Press(TEXT("Exit"));
			TestTrue("about saving", IsOffering(TEXT("Question.Save")) && IsOffering(TEXT("Question.Discard")) && !IsOffering(TEXT("Question.Buy")));
			Press(TEXT("Question.Save"));
			TestTrue("then about paying", IsOffering(TEXT("Question.Buy")) && !IsOffering(TEXT("Question.Save")));
			Press(TEXT("Question.Stay"));
			TestEqual("still open", Closed, 0);
		});

		It("sells what is missing from a friend's look", [this, Price]()
		{
			FAppearance Friend = Looks::Default(EFootballTeam::Home);
			Friend.HeadItems[0].Item = "Crown";
			Friend.bGloves = true;
			Locker->Open(ELockerSection::Presets);
			StaticCastSharedPtr<SEditableTextBox>(Locker->Find("Code"))->SetText(FText::FromString(LookCode::Write(Friend)));
			Press(TEXT("Code.Use"));
			TestTrue("shown", Look().bGloves);
			Press(TEXT("Save"));
			TestEqual("cannot be worn out of here", Closed, 0);
			Press(TEXT("Question.Stay"));
			Press(TEXT("Preset.0"));
			Press(TEXT("Preset.Keep"));
			TestTrue("but can be kept to save up for", ULockerSave::Load()->Presets[0].Look.bGloves);
			Save->Wallet.Earn(Price + UJustFootballSettings::Get().Money.Common);
			Press(TEXT("Buy"));
			Press(TEXT("Buy"));
			TestEqual("both at once", Save->Wallet.GetCoins(), 0);
		});

		It("does not let anybody leave as a lookalike for nothing", [this]()
		{
			// As from a friend's code.
			const FAppearance Before = Look();
			Session->Change([](FAppearance& Changed) { Changed = Lookalikes::LookOf("Viking"); });
			Press(TEXT("Save"));
			TestEqual("cannot be worn out of here", Closed, 0);
			TestFalse("nor paid for without coins", IsOffering(TEXT("Question.Buy")));
			Press(TEXT("Question.TakeOff"));
			TestEqual("closed", Closed, 1);
			TestTrue("back to how they came in", ULockerSave::Load()->Worn == Before);
		});

		It("has what was bought in the shop among the presets, by name and ready to wear", [this]()
		{
			Save->Presets[0] = {true, Looks::Default(EFootballTeam::Away)};
			Save->Wallet.Earn(UJustFootballSettings::Get().Money.Star);
			Save->BuyLookalike("Viking");
			Locker->Open(ELockerSection::Presets);
			const auto Says = [this](const FText& Words)
			{
				return ScreenLayout::Arrange(Locker.ToSharedRef(), FVector2D(1920.0, 1080.0)).ContainsByPredicate([&Words](const FArrangedWidget& Shown)
				{
					return Shown.Widget->GetType() == "STextBlock" && static_cast<const STextBlock&>(*Shown.Widget).GetText().EqualTo(Words);
				});
			};
			TestTrue("named", Says(Wardrobe::Find(EWardrobe::Lookalike, "Viking")->Name));
			Press(TEXT("Preset.1"));
			Press(TEXT("Preset.Wear"));
			TestTrue("on", Look() == Lookalikes::LookOf("Viking"));
			TestFalse("with nothing to pay", IsOffering(TEXT("Buy")));
			Press(TEXT("Save"));
			TestTrue("worn", ULockerSave::Load()->Worn == Lookalikes::LookOf("Viking"));
		});
	});

	Describe("on a phone", [this]()
	{
		// The usual shape for a phone, and the squarest.
		static const FVector2D PhoneShapes[] = {FVector2D(2400.0, 1080.0), FVector2D(1920.0, 1080.0)};

		BeforeEach([this]()
		{
			SAssignNew(Locker, SLocker)
				.Session(Session)
				.Save(Save.Get())
				.Thumbs(true)
				.OnClosed_Lambda([this]() { ++Closed; });
		});

		It("has nothing too small to press, or to read", [this]()
		{
			// about 5 mm and 1.4 mm on a phone.
			constexpr double Smallest = 78.0;
			constexpr float SmallestWords = 21.f;

			ForEachPage([this](const FString& Page)
			{
				for (const FArrangedWidget& Shown : ScreenLayout::Arrange(Locker.ToSharedRef(), PhoneShapes[0]))
				{
					const FVector2D Size(Shown.Geometry.GetLocalSize());
					if (ScreenLayout::IsForPressing(*Shown.Widget) && Size.GetMin() < Smallest)
					{
						AddError(FString::Printf(TEXT("%s has a %s only %.0f by %.0f"), *Page, *Shown.Widget->GetTypeAsString(), Size.X, Size.Y));
					}
					if (Shown.Widget->GetType() == "STextBlock")
					{
						const STextBlock& Words = static_cast<const STextBlock&>(*Shown.Widget);
						if (Words.GetFont().Size < SmallestWords)
						{
							AddError(FString::Printf(TEXT("%s says \"%s\" in size %.0f"), *Page, *Words.GetText().ToString(), Words.GetFont().Size));
						}
						if (Words.GetDesiredSize().X > Size.X + 1.0)
						{
							AddError(FString::Printf(TEXT("%s cuts \"%s\" short, at %.0f of %.0f"), *Page, *Words.GetText().ToString(), Size.X, Words.GetDesiredSize().X));
						}
					}
				}
			});
		});

		It("never needs a keyboard", [this]()
		{
			ForEachPage([this](const FString& Page)
			{
				for (const FArrangedWidget& Shown : ScreenLayout::Arrange(Locker.ToSharedRef(), PhoneShapes[0]))
				{
					TestFalse(Page, Shown.Widget->GetType() == "SEditableTextBox");
				}
			});
		});

		It("reaches both edges of the screen", [this]()
		{
			for (const FVector2D& Window : PhoneShapes)
			{
				TestTrue("left", AreaOf(TEXT("Section.Face"), Window).Left < 70.f);
				TestTrue("right", AreaOf(TEXT("Save"), Window).Right > Window.X - 70.0);
			}
		});

		It("fits everything in without overlapping", [this]()
		{
			for (const FVector2D& Window : PhoneShapes)
			{
				const float PanelLeft = AreaOf(TEXT("Exit"), Window).Left;
				const float PanelRight = AreaOf(TEXT("Save"), Window).Right;
				TestTrue("the tools clear the sections", AreaOf(TEXT("Undo"), Window).Left > AreaOf(TEXT("Section.Face"), Window).Right);
				TestTrue("and the panel", AreaOf(TEXT("Reset"), Window).Right < PanelLeft);
				ForEachPage([&](const FString& Page)
				{
					for (const FArrangedWidget& Shown : ScreenLayout::Arrange(Locker.ToSharedRef(), Window))
					{
						const FSlateRect Area = Shown.Geometry.GetLayoutBoundingRect();
						if (ScreenLayout::IsForPressing(*Shown.Widget) && Area.Right > PanelRight + 1.f)
						{
							AddError(FString::Printf(TEXT("%s runs %.0f off the panel"), *Page, Area.Right - PanelRight));
						}
					}
				});
			}
		});

		It("has room for the coins and the button to buy with, however much there is", [this]()
		{
			Session->Change([](FAppearance& Changed)
			{
				Changed.HeadItems[0].Item = "Crown";
				Changed.FaceItems[0].Item = "NinjaMask";
				Changed.BodyItems[0].Item = "Wings";
			});
			for (const int32 Coins : {0, 99999})
			{
				Save->Wallet.Earn(Coins);
				for (const FVector2D& Window : PhoneShapes)
				{
					const FSlateRect Buy = AreaOf(TEXT("Buy"), Window);
					TestTrue("clear of the sections", Buy.Left > AreaOf(TEXT("Section.Face"), Window).Right);
					TestTrue("and the panel", Buy.Right < AreaOf(TEXT("Exit"), Window).Left);
					TestTrue("and the tools", Buy.Bottom < AreaOf(TEXT("Undo"), Window).Top);
				}
			}
		});

		It("goes back when the phone's back button is pressed, but asks about changes", [this]()
		{
			const FKeyEvent Back(EKeys::Android_Back, FModifierKeysState(), 0, false, 0, 0);
			Press(TEXT("Randomize"));
			Locker->OnKeyDown(FGeometry(), Back);
			TestEqual("asked", Closed, 0);
			Press(TEXT("Question.Stay"));
			Press(TEXT("Undo"));
			Locker->OnKeyDown(FGeometry(), Back);
			TestEqual("closed", Closed, 1);
		});

		It("wears a look from a copied code", [this]()
		{
			FRandomStream Dice(5);
			const FAppearance Friend = Looks::Random(Dice);
			FString Before;
			FPlatformApplicationMisc::ClipboardPaste(Before);
			FPlatformApplicationMisc::ClipboardCopy(*LookCode::Write(Friend));
			Locker->Open(ELockerSection::Presets);
			Press(TEXT("Code.Paste"));
			TestTrue("worn", Look().Hair == Friend.Hair && Look().ShirtColour == Friend.ShirtColour);
			FPlatformApplicationMisc::ClipboardCopy(*Before);
		});
	});
}

namespace LockerPlay
{
	AMainMenuController* FindController()
	{
		const UWorld* World = AutomationCommon::GetAnyGameWorld();
		return World ? Cast<AMainMenuController>(World->GetFirstPlayerController()) : nullptr;
	}

	TSharedPtr<SLocker> FindLocker()
	{
		const AMainMenuController* Controller = FindController();
		return Controller ? Controller->GetLocker() : nullptr;
	}

	/** Starts again from a new save, with some coins in it. */
	void StartWith(int32 Coins)
	{
		UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0);
		ULockerSave* Save = ULockerSave::Load();
		Save->Wallet.Earn(Coins);
		Save->Store();
	}

	bool ArePicturesReady()
	{
		const APictureBooth* Booth = Cast<APictureBooth>(UGameplayStatics::GetActorOfClass(AutomationCommon::GetAnyGameWorld(), APictureBooth::StaticClass()));
		return Booth && Booth->IsIdle();
	}

	/** A spot on a widget, from 0,0 at the top left to 1,1 at the bottom right. */
	FVector2D SpotOn(const SWidget& Target, double Across, double Down = 0.5)
	{
		return FVector2D(Target.GetTickSpaceGeometry().GetAbsolutePositionAtCoordinates(FVector2D(Across, Down)));
	}

	/** Holds the mouse button down from one place to the other. */
	void Drag(const FVector2D& From, const FVector2D& To)
	{
		constexpr int32 Steps = 8;

		FSlateApplication& Slate = FSlateApplication::Get();
		const TSet<FKey> Held = {EKeys::LeftMouseButton};
		const FModifierKeysState NoModifiers;
		Slate.SetCursorPos(From);
		Slate.ProcessMouseMoveEvent(FPointerEvent(FSlateApplicationBase::CursorPointerIndex, From, From, TSet<FKey>(), EKeys::Invalid, 0.f, NoModifiers));
		Slate.ProcessMouseButtonDownEvent(nullptr, FPointerEvent(FSlateApplicationBase::CursorPointerIndex, From, From, Held, EKeys::LeftMouseButton, 0.f, NoModifiers));
		for (int32 Step = 1; Step <= Steps && From != To; ++Step)
		{
			Slate.ProcessMouseMoveEvent(FPointerEvent(FSlateApplicationBase::CursorPointerIndex, FMath::Lerp(From, To, static_cast<double>(Step) / Steps), FMath::Lerp(From, To, (Step - 1.0) / Steps), Held, EKeys::Invalid, 0.f, NoModifiers));
		}
		Slate.ProcessMouseButtonUpEvent(FPointerEvent(FSlateApplicationBase::CursorPointerIndex, To, To, TSet<FKey>(), EKeys::LeftMouseButton, 0.f, NoModifiers));
	}

	void Click(const TSharedPtr<SWidget>& Target)
	{
		if (Target)
		{
			Drag(SpotOn(*Target, 0.5), SpotOn(*Target, 0.5));
		}
	}

	void Scroll(const FVector2D& At, float Notches)
	{
		FSlateApplication::Get().SetCursorPos(At);
		FSlateApplication::Get().ProcessMouseWheelOrGestureEvent(FPointerEvent(FSlateApplicationBase::CursorPointerIndex, At, At, TSet<FKey>(), EKeys::MouseWheelAxis, Notches, FModifierKeysState()), nullptr);
	}

	/** Slides fingers from some places to others, all at once. */
	void Swipe(const TArray<TPair<FVector2D, FVector2D>>& Fingers)
	{
		constexpr int32 Steps = 12;

		FSlateApplication& Slate = FSlateApplication::Get();
		const FPlatformUserId User = FSlateApplicationBase::SlateAppPrimaryPlatformUser;
		const FInputDeviceId Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
		for (int32 Finger = 0; Finger < Fingers.Num(); ++Finger)
		{
			Slate.OnTouchStarted(nullptr, Fingers[Finger].Key, 1.f, Finger, User, Device);
		}
		for (int32 Step = 1; Step <= Steps; ++Step)
		{
			for (int32 Finger = 0; Finger < Fingers.Num(); ++Finger)
			{
				if (Fingers[Finger].Key != Fingers[Finger].Value)
				{
					Slate.OnTouchMoved(FMath::Lerp(Fingers[Finger].Key, Fingers[Finger].Value, static_cast<double>(Step) / Steps), 1.f, Finger, User, Device);
				}
			}
		}
		for (int32 Finger = 0; Finger < Fingers.Num(); ++Finger)
		{
			Slate.OnTouchEnded(Fingers[Finger].Value, Finger, User, Device);
		}
	}

	void Tap(const TSharedPtr<SWidget>& Target)
	{
		if (Target)
		{
			Swipe({{SpotOn(*Target, 0.5), SpotOn(*Target, 0.5)}});
		}
	}

	void Capture(const FString& Name)
	{
		FString Folder;
		if (FParse::Value(FCommandLine::Get(), TEXT("JFShots="), Folder))
		{
			FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), true, false);
		}
	}
}

/** Drives the real locker with a simulated mouse, then plays a match in the result. Needs -game, like the other play tests. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayLockerTest, "JustFootball.PlayLocker.dresses the player and wears it in a match",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPlayLockerTest::RunTest(const FString&)
{
	using namespace LockerPlay;

	const auto Do = [](float Wait, TFunction<void()> Step)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Wait));
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Step]() { Step(); return true; }));
	};
	const auto Until = [this](const TCHAR* What, TFunction<bool()> Ready)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([Ready]() { return Ready(); }, [this, What]() { AddError(FString::Printf(TEXT("never happened: %s"), What)); return true; }, 60.f));
	};
	const auto Press = [this](const TCHAR* Name)
	{
		const TSharedPtr<SLocker> Locker = FindLocker();
		const TSharedPtr<SWidget> Widget = Locker ? Locker->Find(Name) : nullptr;
		TestTrue(FString::Printf(TEXT("%s can be clicked"), Name), Widget.IsValid());
		Click(Widget);
	};
	const auto Shoot = [Do, Until](const TCHAR* Name)
	{
		Do(1.2f, []() {});
		Until(TEXT("pictures"), []() { return ArePicturesReady(); });
		Do(0.2f, [Name]() { Capture(Name); });
		Do(0.2f, []() {});
	};
	const auto Go = [Do, Shoot](ELockerSection Section, int32 Tab, const TCHAR* Shot)
	{
		Do(0.f, [Section, Tab]() { if (const TSharedPtr<SLocker> Locker = FindLocker()) { Locker->Open(Section, Tab); } });
		Shoot(Shot);
	};

	const FMoneyTuning& Money = UJustFootballSettings::Get().Money;
	constexpr int32 Spare = 45;
	StartWith(Money.Common + Money.Best + Money.Nice + Spare);
	// Somebody new would get the tutorial from Play Now.
	UTutorialSave::NoteSeen();
	AutomationOpenMap(TEXT("/Game/Maps/Arena1v1"), true);
	Until(TEXT("the menu"), []() { return FindController() && FindController()->GetMenu(); });
	Do(2.f, []() { Click(FindController()->GetMenu()->GetButton(EMainMenuButton::Customize)); });
	Until(TEXT("the locker"), []() { return FindLocker().IsValid(); });
	Shoot(TEXT("locker_01_eyes"));

	Go(ELockerSection::Hair, 0, TEXT("locker_02_hair"));
	Do(0.f, [Press]() { Press(TEXT("Hair.Spiky")); });
	Go(ELockerSection::Accessories, 0, TEXT("locker_03_head"));
	Do(0.f, [Press]() { Press(TEXT("HeadItem.Cap")); });
	Do(0.2f, [this]()
	{
		const UFootballerAvatar* Player = FindController()->GetStage()->GetPlayer();
		TestTrue("the player on stage puts it on", Player->GetWorn().HeadItems[0].Item == FName("Cap") && Player->GetWorn().Hair == FName("Spiky"));
	});
	Shoot(TEXT("locker_04_cap"));

	// The rows under the cards have to be scrolled to. That must not zoom in on the player as well.
	Do(0.f, []() { Scroll(SpotOn(*FindLocker(), 0.8, 0.4), -20.f); });
	Do(0.8f, [Press]() { Press(TEXT("Colour 1")); });
	Do(0.3f, []() { Scroll(SpotOn(*FindLocker(), 0.8, 0.4), -20.f); });
	Do(0.8f, [Press]() { Press(TEXT("Adjust")); });
	Do(0.3f, []() { Scroll(SpotOn(*FindLocker(), 0.8, 0.4), -20.f); });
	Shoot(TEXT("locker_04_cap_adjust"));
	const auto CapSize = []() { return FindController()->GetStage()->GetPlayer()->GetWorn().HeadItems[0].Fit.Size; };
	Do(0.f, [this]()
	{
		const TSharedPtr<SWidget> Dial = FindLocker()->Find("Size");
		if (TestTrue("there is a size slider", Dial.IsValid()))
		{
			Drag(SpotOn(*Dial, 0.5), SpotOn(*Dial, 0.9));
		}
	});
	Do(0.2f, [this, CapSize, Press]()
	{
		TestTrue(FString::Printf(TEXT("dragging it makes the cap bigger: %.2f"), CapSize()), CapSize() > 0.5f);
		Press(TEXT("Undo"));
	});
	Do(0.2f, [this, CapSize]() { TestEqual("and one undo takes the whole drag back", CapSize(), 0.f); });

	const TSharedRef<double> Facing = MakeShared<double>(0.0);
	const auto Yaw = []() { return FindController()->GetStage()->GetPlayer()->GetComponentRotation().Yaw; };
	Do(0.f, [Facing, Yaw]()
	{
		*Facing = Yaw();
		Drag(SpotOn(*FindLocker(), 0.4), SpotOn(*FindLocker(), 0.55));
	});
	Do(1.f, [this, Facing, Yaw]()
	{
		const double Turned = FMath::Abs(FRotator::NormalizeAxis(Yaw() - *Facing));
		TestTrue(FString::Printf(TEXT("dragging the background turns the player: %.0f degrees"), Turned), Turned > 20.0);
	});
	Go(ELockerSection::Accessories, 1, TEXT("locker_05_face_items"));
	Go(ELockerSection::Accessories, 2, TEXT("locker_06_body_items"));
	Do(0.f, [Press]() { Press(TEXT("BodyItem.Wings")); });
	Shoot(TEXT("locker_07_wings"));

	// The hair and the wings together, which takes a second click to be sure.
	Do(0.f, [Press]() { Press(TEXT("Buy")); });
	Do(0.3f, []() { Capture(TEXT("locker_07_sure")); });
	Do(0.3f, [Press]() { Press(TEXT("Buy")); });
	Do(0.3f, [this, Nice = Money.Nice]()
	{
		const ULockerSave* Bought = ULockerSave::Load();
		TestTrue("both bought", Bought->Wallet.Owns(EWardrobe::Hair, "Spiky") && Bought->Wallet.Owns(EWardrobe::BodyItem, "Wings"));
		TestEqual("and paid for", Bought->Wallet.GetCoins(), Nice + Spare);
		Capture(TEXT("locker_07_bought"));
	});
	Go(ELockerSection::Kit, 0, TEXT("locker_08_shirt"));
	Go(ELockerSection::Kit, 1, TEXT("locker_09_shorts"));
	Go(ELockerSection::Kit, 2, TEXT("locker_10_socks"));
	Go(ELockerSection::Kit, 3, TEXT("locker_11_boots"));
	Do(0.f, [Press]() { Press(TEXT("Boots.HighTop")); });
	Go(ELockerSection::Kit, 4, TEXT("locker_12_extras"));
	Go(ELockerSection::Body, 0, TEXT("locker_13_body"));
	Go(ELockerSection::Face, 3, TEXT("locker_14_mouth"));
	Do(0.f, []() { FindLocker()->Open(ELockerSection::Presets); });
	Do(0.3f, [Press]() { Press(TEXT("Preset.Keep")); });
	Shoot(TEXT("locker_15_presets"));

	Do(0.f, [Press]() { Press(TEXT("Exit")); });
	Do(0.3f, [this]()
	{
		TestTrue("asks before leaving", FindLocker().IsValid());
		Capture(TEXT("locker_16_question"));
	});
	Do(0.3f, [Press]() { Press(TEXT("Question.Save")); });
	Do(0.3f, [this]()
	{
		TestTrue("the boots still have to be paid for", FindLocker().IsValid());
		Capture(TEXT("locker_16_question_buy"));
	});
	Do(0.3f, [Press]() { Press(TEXT("Question.Buy")); });
	Do(1.5f, [this]()
	{
		TestFalse("the locker has closed", FindLocker().IsValid());
		TestEqual("with the change", ULockerSave::Load()->Wallet.GetCoins(), Spare);
		TestTrue("back on the menu", FindController()->GetStage()->GetView() == EStageView::Menu);
		Capture(TEXT("locker_17_menu"));
	});
	Do(0.3f, []() { Click(FindController()->GetMenu()->GetButton(EMainMenuButton::Play)); });
	Do(0.3f, []() { Click(FindController()->GetMenu()->GetButton(EMainMenuButton::VsComputer)); });

	const auto FindMatch = []()
	{
		const UWorld* World = AutomationCommon::GetAnyGameWorld();
		return World ? World->GetAuthGameMode<AFootballMatch>() : nullptr;
	};
	Until(TEXT("the match"), [FindMatch]() { return FindMatch() && FindMatch()->GetRules().GetPhase() == EMatchPhase::Playing; });
	Do(0.f, [this, FindMatch]()
	{
		const FAppearance& Worn = FindMatch()->GetPlayer(EFootballTeam::Home)->GetAvatar()->GetWorn();
		TestTrue("they play in what was saved", Worn == ULockerSave::Load()->Worn);
		TestTrue("cap, wings and high-tops", Worn.HeadItems[0].Item == FName("Cap") && Worn.BodyItems[0].Item == FName("Wings") && Worn.Boots == FName("HighTop"));
		Capture(TEXT("locker_18_match"));
	});
	Do(0.3f, []() { UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0); });
	return true;
}

/** The same screens with fingers instead of a mouse, all the way from the menu into a match. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayLockerThumbsTest, "JustFootball.PlayLocker.works with fingers on a phone",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPlayLockerThumbsTest::RunTest(const FString&)
{
	using namespace LockerPlay;

	const auto Do = [](float Wait, TFunction<void()> Step)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Wait));
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Step]() { Step(); return true; }));
	};
	const auto Until = [this](const TCHAR* What, TFunction<bool()> Ready)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([Ready]() { return Ready(); }, [this, What]() { AddError(FString::Printf(TEXT("never happened: %s"), What)); return true; }, 60.f));
	};
	const auto TapOn = [this](const TCHAR* Name)
	{
		const TSharedPtr<SLocker> Locker = FindLocker();
		const TSharedPtr<SWidget> Widget = Locker ? Locker->Find(Name) : nullptr;
		TestTrue(FString::Printf(TEXT("%s can be tapped"), Name), Widget.IsValid());
		Tap(Widget);
	};
	const auto Shoot = [Do, Until](const TCHAR* Name)
	{
		Do(1.f, []() {});
		Until(TEXT("pictures"), []() { return ArePicturesReady(); });
		Do(0.2f, [Name]() { Capture(Name); });
		Do(0.2f, []() {});
	};
	const auto Worn = []() -> const FAppearance& { return FindController()->GetStage()->GetPlayer()->GetWorn(); };
	const auto HeightOf = [](const TCHAR* Name) { return SpotOn(*FindLocker()->Find(Name), 0.5).Y; };
	const TSharedRef<double> Was = MakeShared<double>(0.0);

	StartWith(UJustFootballSettings::Get().Money.Common);
	UTutorialSave::NoteSeen();
	AutomationOpenMap(TEXT("/Game/Maps/Arena1v1?Touch"), true);
	Until(TEXT("the menu"), []() { return FindController() && FindController()->GetMenu(); });
	Do(2.f, []() { Capture(TEXT("thumbs_01_menu")); });
	Do(0.3f, []() { Tap(FindController()->GetMenu()->GetButton(EMainMenuButton::Customize)); });
	Until(TEXT("the locker"), []() { return FindLocker().IsValid(); });
	Shoot(TEXT("thumbs_02_eyes"));

	// A swipe that starts on a card moves the page, and does not put the card on.
	Do(0.f, [TapOn]() { TapOn(TEXT("Section.Hair")); });
	Do(0.5f, [Was, HeightOf]()
	{
		*Was = HeightOf(TEXT("Hair.Spiky"));
		const FVector2D From = SpotOn(*FindLocker()->Find("Hair.Spiky"), 0.5);
		Swipe({{From, From - FVector2D(4.0, 150.0)}});
	});
	Do(1.f, [this, Was, HeightOf, Worn]()
	{
		TestTrue("swiping scrolls the cards", *Was - HeightOf(TEXT("Hair.Spiky")) > 80.0);
		TestFalse("without wearing one", Worn().Hair == FName("Spiky"));
		const FVector2D From = SpotOn(*FindLocker()->Find("Hair.Spiky"), 0.5);
		Swipe({{From, From + FVector2D(0.0, 400.0)}});
	});
	Do(1.5f, [TapOn]() { TapOn(TEXT("Hair.Spiky")); });
	Do(0.3f, [this, Worn]() { TestTrue("a tap wears it", Worn().Hair == FName("Spiky")); });
	Shoot(TEXT("thumbs_03_hair"));

	// Sliders only move sideways, so that the page can be scrolled across them.
	Do(0.f, [TapOn]() { TapOn(TEXT("Section.Body")); });
	Do(0.5f, [Was, HeightOf]()
	{
		*Was = HeightOf(TEXT("Height"));
		const FVector2D From = SpotOn(*FindLocker()->Find("Height"), 0.8);
		Swipe({{From, From - FVector2D(3.0, 120.0)}});
	});
	Do(1.f, [this, Was, HeightOf, Worn]()
	{
		TestTrue("swiping over a slider scrolls", *Was - HeightOf(TEXT("Height")) > 60.0);
		TestEqual("and leaves it alone", Worn().Height, 0.f);
		const TSharedPtr<SWidget> Dial = FindLocker()->Find("Height");
		Swipe({{SpotOn(*Dial, 0.5), SpotOn(*Dial, 0.9) + FVector2D(0.0, 6.0)}});
	});
	Do(0.3f, [this, Worn]() { TestTrue("sliding it sideways moves it", Worn().Height > 0.5f); });
	Shoot(TEXT("thumbs_04_body"));

	const auto CameraDistance = []()
	{
		const AMainMenuStage* Stage = FindController()->GetStage();
		return FVector::Dist2D(FindController()->PlayerCameraManager->GetCameraLocation(), Stage->GetPlayer()->GetComponentLocation());
	};
	const auto Yaw = []() { return FindController()->GetStage()->GetPlayer()->GetComponentRotation().Yaw; };
	Do(0.f, [Was, Yaw]()
	{
		*Was = Yaw();
		Swipe({{SpotOn(*FindLocker(), 0.25), SpotOn(*FindLocker(), 0.4)}});
	});
	Do(1.f, [this, Was, Yaw, CameraDistance]()
	{
		TestTrue("a swipe turns the player", FMath::Abs(FRotator::NormalizeAxis(Yaw() - *Was)) > 20.0);
		*Was = CameraDistance();
		const SLocker& Locker = *FindLocker();
		Swipe({{SpotOn(Locker, 0.32), SpotOn(Locker, 0.25)}, {SpotOn(Locker, 0.38), SpotOn(Locker, 0.45)}});
	});
	Do(1.5f, [this, Was, CameraDistance]() { TestTrue("spreading two fingers goes closer", CameraDistance() < *Was * 0.8); });

	const auto Go = [Do, Shoot](ELockerSection Section, int32 Tab, const TCHAR* Shot)
	{
		Do(0.f, [Section, Tab]() { FindLocker()->Open(Section, Tab); });
		Shoot(Shot);
	};
	Do(0.f, []() { FindLocker()->Open(ELockerSection::Accessories); });
	Do(0.5f, [TapOn]() { TapOn(TEXT("HeadItem.Cap")); });
	Shoot(TEXT("thumbs_05_head"));
	Do(0.f, []() { Scroll(SpotOn(*FindLocker(), 0.8, 0.4), -60.f); });
	Do(0.8f, [TapOn]() { TapOn(TEXT("Adjust")); });
	Do(0.3f, []() { Scroll(SpotOn(*FindLocker(), 0.8, 0.4), -60.f); });
	Shoot(TEXT("thumbs_06_adjust"));
	Go(ELockerSection::Kit, 0, TEXT("thumbs_07_shirt"));
	Go(ELockerSection::Kit, 3, TEXT("thumbs_08_boots"));
	Do(0.f, []() { FindLocker()->Open(ELockerSection::Presets); });
	Do(0.3f, [TapOn]() { TapOn(TEXT("Preset.Keep")); });
	Shoot(TEXT("thumbs_09_presets"));
	Do(0.f, [TapOn]() { TapOn(TEXT("Exit")); });
	Do(0.3f, []() { Capture(TEXT("thumbs_10_question")); });
	Do(0.3f, [TapOn]() { TapOn(TEXT("Question.Save")); });
	Do(0.3f, []() { Capture(TEXT("thumbs_10_question_buy")); });
	Do(0.3f, [TapOn]() { TapOn(TEXT("Question.Buy")); });
	Do(1.5f, [this]()
	{
		TestFalse("the locker has closed", FindLocker().IsValid());
		Tap(FindController()->GetMenu()->GetButton(EMainMenuButton::Play));
	});
	Do(0.5f, []() { Tap(FindController()->GetMenu()->GetButton(EMainMenuButton::VsComputer)); });
	const auto FindMatch = []()
	{
		const UWorld* World = AutomationCommon::GetAnyGameWorld();
		return World ? World->GetAuthGameMode<AFootballMatch>() : nullptr;
	};
	Until(TEXT("the match"), [FindMatch]() { return FindMatch() && FindMatch()->GetRules().GetPhase() == EMatchPhase::Playing; });
	Do(0.f, [this, FindMatch]()
	{
		TestTrue("they wear what was saved", FindMatch()->GetPlayer(EFootballTeam::Home)->GetAvatar()->GetWorn().Hair == FName("Spiky"));
		const AFootballPlayerController* Controller = Cast<AFootballPlayerController>(FindMatch()->GetWorld()->GetFirstPlayerController());
		TestTrue("the touch controls are up", Controller && Controller->IsUsingTouchscreen());
	});
	Do(0.3f, []() { UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0); });
	return true;
}

/** Buys a lookalike from the main menu and puts it on, with a mouse and then with fingers. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayShopTest, "JustFootball.PlayShop.sells a look that is then in the locker",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPlayShopTest::RunTest(const FString&)
{
	using namespace LockerPlay;

	const auto Do = [](float Wait, TFunction<void()> Step)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Wait));
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Step]() { Step(); return true; }));
	};
	const auto Until = [this](const TCHAR* What, TFunction<bool()> Ready)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([Ready]() { return Ready(); }, [this, What]() { AddError(FString::Printf(TEXT("never happened: %s"), What)); return true; }, 60.f));
	};
	const auto Shoot = [Do, Until](const FString& Name)
	{
		Do(1.2f, []() {});
		Until(TEXT("pictures"), []() { return ArePicturesReady(); });
		Do(0.2f, [Name]() { Capture(Name); });
		Do(0.2f, []() {});
	};
	const auto FindShop = []() -> TSharedPtr<SShop> { return FindController() ? FindController()->GetShop() : nullptr; };
	const auto Worn = []() -> const FAppearance& { return FindController()->GetStage()->GetPlayer()->GetWorn(); };

	const int32 Star = UJustFootballSettings::Get().Money.Star;
	UTutorialSave::NoteSeen();
	for (const bool bThumbs : {false, true})
	{
		const FString Shot = bThumbs ? TEXT("shop_thumbs_") : TEXT("shop_");
		const auto Press = [this, bThumbs](const TSharedPtr<SWidget>& Widget, const TCHAR* What)
		{
			TestTrue(FString::Printf(TEXT("%s can be pressed"), What), Widget.IsValid());
			bThumbs ? Tap(Widget) : Click(Widget);
		};
		const auto PressInShop = [Press, FindShop](const TCHAR* Name) { Press(FindShop() ? FindShop()->Find(Name) : nullptr, Name); };

		Do(0.f, [Star]() { StartWith(Star + 45); });
		Do(0.f, [bThumbs]() { AutomationOpenMap(bThumbs ? TEXT("/Game/Maps/Arena1v1?Touch") : TEXT("/Game/Maps/Arena1v1"), true); });
		Until(TEXT("the menu"), []() { return FindController() && FindController()->GetMenu() && !FindLocker(); });
		Do(2.f, [Shot]() { Capture(Shot + TEXT("1_menu")); });
		Do(0.3f, [Press]() { Press(FindController()->GetMenu()->GetButton(EMainMenuButton::Shop), TEXT("Shop")); });
		Until(TEXT("the shop"), [FindShop]() { return FindShop().IsValid(); });
		Do(0.5f, [this, FindShop, Worn]() { TestTrue("somebody is tried on", Worn() == Lookalikes::LookOf(FindShop()->GetChosen())); });
		Shoot(Shot + TEXT("2_short"));

		Do(0.f, [PressInShop]() { PressInShop(TEXT("Lookalike.Viking")); });
		Do(0.5f, [this, Worn]() { TestTrue("tried on", Worn() == Lookalikes::LookOf("Viking")); });
		Shoot(Shot + TEXT("3_buy"));
		Do(0.f, [PressInShop]() { PressInShop(TEXT("Buy")); });
		Do(0.3f, [this, Star, PressInShop]()
		{
			TestEqual("asks first", ULockerSave::Load()->Wallet.GetCoins(), Star + 45);
			PressInShop(TEXT("Buy"));
		});
		Do(0.3f, [this]()
		{
			const ULockerSave* Save = ULockerSave::Load();
			TestEqual("paid", Save->Wallet.GetCoins(), 45);
			TestTrue("among the presets", Save->Presets[0].bUsed && Save->Presets[0].Look == Lookalikes::LookOf("Viking"));
		});
		Shoot(Shot + TEXT("4_bought"));
		Do(0.f, [PressInShop]() { PressInShop(TEXT("Wear")); });
		Do(0.3f, [PressInShop]() { PressInShop(TEXT("Back")); });
		Do(1.5f, [this, FindShop, Worn, Shot]()
		{
			TestFalse("the shop has closed", FindShop().IsValid());
			TestTrue("wearing it on the menu", Worn() == Lookalikes::LookOf("Viking") && FindController()->GetStage()->GetView() == EStageView::Menu);
			Capture(Shot + TEXT("5_menu"));
		});
		Do(0.3f, [Press]() { Press(FindController()->GetMenu()->GetButton(EMainMenuButton::Customize), TEXT("Customize")); });
		Until(TEXT("the locker"), []() { return FindLocker().IsValid(); });
		Do(0.f, []() { FindLocker()->Open(ELockerSection::Presets); });
		Shoot(Shot + TEXT("6_presets"));
	}
	Do(0.3f, []() { UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0); });
	return true;
}

#endif
