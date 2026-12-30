#include "Core/JustFootballSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Locker/LockerSave.h"
#include "Locker/LockerSession.h"
#include "Locker/Lookalikes.h"
#include "Misc/AutomationTest.h"
#include "Tests/ScreenLayout.h"
#include "UI/Shop.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Text/STextBlock.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FShopSpec, "JustFootball.Shop",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	TSharedPtr<FLockerSession> Session;
	TStrongObjectPtr<ULockerSave> Save;
	TSharedPtr<SShop> Shop;
	int32 Closed = 0;
	int32 Sales = 0;

	const FMoneyTuning& Money() const { return UJustFootballSettings::Get().Money; }

	void Open(bool bThumbs = false)
	{
		Session = MakeShared<FLockerSession>(Save->Worn);
		SAssignNew(Shop, SShop)
			.Session(Session)
			.Save(Save.Get())
			.Thumbs(bThumbs)
			.OnBought_Lambda([this]() { ++Sales; })
			.OnClosed_Lambda([this]() { ++Closed; });
	}

	/** Whether it can be seen, and pressed. */
	bool IsOffering(const TCHAR* Name)
	{
		const TSharedPtr<SWidget> Wanted = Shop->Find(Name);
		return ScreenLayout::Arrange(Shop.ToSharedRef(), FVector2D(1920.0, 1080.0)).ContainsByPredicate([&Wanted](const FArrangedWidget& Shown) { return Shown.Widget == Wanted; }) && Wanted->IsEnabled();
	}

	void Press(const TCHAR* Name)
	{
		if (TestTrue(FString::Printf(TEXT("%s can be pressed"), Name), IsOffering(Name)))
		{
			const FKeyEvent Enter(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
			Shop->Find(Name)->OnKeyDown(FGeometry(), Enter);
			Shop->Find(Name)->OnKeyUp(FGeometry(), Enter);
		}
	}
END_DEFINE_SPEC(FShopSpec)

void FShopSpec::Define()
{
	BeforeEach([this]()
	{
		UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0);
		Save.Reset(ULockerSave::Load());
		Closed = 0;
		Sales = 0;
		Open();
	});
	AfterEach([this]()
	{
		Shop.Reset();
		Session.Reset();
		Save.Reset();
		UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0);
	});

	It("has a card for everybody, who can be tried on without paying", [this]()
	{
		for (const FWardrobeItem& Person : Wardrobe::Items(EWardrobe::Lookalike))
		{
			Shop->Choose(NAME_None);
			const TSharedPtr<SWidget> Card = Shop->Find(Person.Key);
			if (TestTrue(Person.Key.ToString(), Card.IsValid()))
			{
				const FKeyEvent Enter(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
				Card->OnKeyDown(FGeometry(), Enter);
				Card->OnKeyUp(FGeometry(), Enter);
				TestEqual("picked", Shop->GetChosen(), Person.Id);
				TestTrue("on", Session->Get() == Lookalikes::LookOf(Person.Id));
			}
		}
		TestTrue("their own look is left alone", ULockerSave::Load()->Worn == Looks::Default(EFootballTeam::Home));
	});

	It("sells nothing without the coins, and says how many are missing", [this]()
	{
		Save->Wallet.Earn(Money().Star - 20);
		Shop->Choose("Viking");
		TestFalse("no buying", IsOffering(TEXT("Buy")));
		TestTrue("twenty", Shop->GetMessage().ToString().Contains(TEXT("20 more")));
		Save->Wallet.Earn(20);
		TestTrue("until there is enough", IsOffering(TEXT("Buy")));
	});

	It("asks before selling, and puts what is bought among their looks", [this]()
	{
		Save->Wallet.Earn(Money().Star + 5);
		Shop->Choose("Viking");
		Press(TEXT("Buy"));
		TestEqual("not yet", Save->Wallet.GetCoins(), Money().Star + 5);
		Press(TEXT("Buy"));
		TestEqual("sales", Sales, 1);

		const ULockerSave* Back = ULockerSave::Load();
		TestEqual("paid", Back->Wallet.GetCoins(), 5);
		TestTrue("a preset", Back->Presets[0].bUsed && Back->Presets[0].Look == Lookalikes::LookOf("Viking"));
		TestFalse("no longer for sale", IsOffering(TEXT("Buy")));
	});

	It("forgets the question when somebody else is picked", [this]()
	{
		Save->Wallet.Earn(Money().Star * 2);
		Shop->Choose("Viking");
		Press(TEXT("Buy"));
		Shop->Choose("Pharaoh");
		Press(TEXT("Buy"));
		TestEqual("nothing sold", Sales, 0);
	});

	It("puts on what is theirs", [this]()
	{
		Save->Wallet.Earn(Money().Star);
		Save->BuyLookalike("Viking");
		Shop->Choose("Viking");
		Press(TEXT("Wear"));
		TestTrue("worn", ULockerSave::Load()->Worn == Lookalikes::LookOf("Viking"));
		TestFalse("once is enough", IsOffering(TEXT("Wear")));
	});

	It("warns before a look that is not kept anywhere is lost", [this]()
	{
		Save->Worn.ShirtColour = FColor(12, 34, 56);
		const FAppearance Own = Save->Worn;
		Save->Wallet.Earn(Money().Star);
		Save->BuyLookalike("Viking");
		Shop->Choose("Viking");
		Press(TEXT("Wear"));
		TestTrue("not yet", Save->Worn == Own);
		Press(TEXT("Wear"));
		TestTrue("now", Save->Worn == Lookalikes::LookOf("Viking"));
	});

	It("starts with somebody they have not got", [this]()
	{
		const TConstArrayView<FWardrobeItem> People = Wardrobe::Items(EWardrobe::Lookalike);
		TestEqual("the first", Shop->GetChosen(), People[0].Id);
		Save->Wallet.Earn(1000000);
		Save->BuyLookalike(People[0].Id);
		Open();
		TestEqual("the next", Shop->GetChosen(), People[1].Id);
		for (const FWardrobeItem& Person : People)
		{
			Save->BuyLookalike(Person.Id);
		}
		Open();
		TestEqual("or the first again, with all of them bought", Shop->GetChosen(), People[0].Id);
	});

	It("closes with its button, Escape and a phone's back button", [this]()
	{
		Press(TEXT("Back"));
		TestEqual("button", Closed, 1);
		Shop->OnKeyDown(FGeometry(), FKeyEvent(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0));
		TestEqual("Escape", Closed, 2);
		Shop->OnKeyDown(FGeometry(), FKeyEvent(EKeys::Android_Back, FModifierKeysState(), 0, false, 0, 0));
		TestEqual("back", Closed, 3);
	});

	It("has nothing too small or cut short, whatever there is to say", [this]()
	{
		// As in the locker: about 5 mm and 1.4 mm on a phone.
		constexpr double Smallest = 78.0;
		constexpr float SmallestWords = 21.f;

		const auto Check = [this](const TCHAR* When, bool bThumbs)
		{
			for (const FArrangedWidget& Shown : ScreenLayout::Arrange(Shop.ToSharedRef(), FVector2D(bThumbs ? 2400.0 : 1920.0, 1080.0)))
			{
				const FVector2D Size(Shown.Geometry.GetLocalSize());
				if (bThumbs && ScreenLayout::IsForPressing(*Shown.Widget) && Size.GetMin() < Smallest)
				{
					AddError(FString::Printf(TEXT("%s: a %s is only %.0f by %.0f"), When, *Shown.Widget->GetTypeAsString(), Size.X, Size.Y));
				}
				if (Shown.Widget->GetType() == "STextBlock")
				{
					const STextBlock& Words = static_cast<const STextBlock&>(*Shown.Widget);
					const FVector2D Needed(Words.GetDesiredSize());
					if ((bThumbs && Words.GetFont().Size < SmallestWords) || Needed.X > Size.X + 1.0 || Needed.Y > Size.Y + 1.0)
					{
						AddError(FString::Printf(TEXT("%s: \"%s\" in size %.0f has %.0f by %.0f of %.0f by %.0f"), When, *Words.GetText().ToString(), Words.GetFont().Size, Size.X, Size.Y, Needed.X, Needed.Y));
					}
				}
			}
		};
		for (const bool bThumbs : {false, true})
		{
			Save->Wallet = FWallet();
			Save->Worn.ShirtColour = FColor(12, 34, 56);
			Open(bThumbs);
			Check(TEXT("short of coins"), bThumbs);
			Save->Wallet.Earn(99999);
			Check(TEXT("for sale"), bThumbs);
			Press(TEXT("Buy"));
			Check(TEXT("asking"), bThumbs);
			Press(TEXT("Buy"));
			Check(TEXT("bought"), bThumbs);
			Press(TEXT("Wear"));
			Check(TEXT("warning"), bThumbs);
			Press(TEXT("Wear"));
			Check(TEXT("worn"), bThumbs);
		}
	});
}

#endif
