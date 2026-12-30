#include "Core/JustFootballSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Locker/Appearance.h"
#include "Locker/LockerSave.h"
#include "Locker/Lookalikes.h"
#include "Locker/Wallet.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FWalletSpec, "JustFootball.Wallet",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	const FAppearance Home = Looks::Default(EFootballTeam::Home);
	static const FMoneyTuning& Money() { return UJustFootballSettings::Get().Money; }

	/** The default look with a common, a nice and a best thing on. */
	FAppearance Fancy() const
	{
		FAppearance Look = Home;
		Look.Hair = "Spiky";
		Look.Boots = "HighTop";
		Look.HeadItems[0].Item = "Crown";
		return Look;
	}
END_DEFINE_SPEC(FWalletSpec)

void FWalletSpec::Define()
{
	Describe("the prices", [this]()
	{
		It("leave a newcomer plenty to choose from", [this]()
		{
			int32 Free = 0;
			int32 All = 0;
			for (const EWardrobe Kind : Wardrobe::Kinds)
			{
				int32 FreeHere = 0;
				for (const FWardrobeItem& Item : Wardrobe::Items(Kind))
				{
					FreeHere += Item.Price == EPrice::Free;
				}
				Free += FreeHere;
				All += Wardrobe::Items(Kind).Num();
				if (Kind != EWardrobe::Extra && Kind != EWardrobe::Knees)
				{
					TestTrue(FString::Printf(TEXT("some of kind %d for nothing"), static_cast<int32>(Kind)), FreeHere > 0);
				}
			}
			const double Share = static_cast<double>(Free) / All;
			AddInfo(FString::Printf(TEXT("%d of %d are free"), Free, All));
			TestTrue(FString::Printf(TEXT("about a third: %.2f"), Share), Share > 0.25 && Share < 0.45);
		});

		It("ask nothing for the looks that both teams start in", [this]()
		{
			for (const EFootballTeam Team : {EFootballTeam::Home, EFootballTeam::Away})
			{
				TestTrue("all free", FWallet().Missing(Looks::Default(Team)).IsEmpty());
			}
		});

		It("keep every item under a name of its own", [this]()
		{
			TSet<FName> Seen;
			for (const EWardrobe Kind : Wardrobe::Kinds)
			{
				for (const FWardrobeItem& Item : Wardrobe::Items(Kind))
				{
					TestFalse(Item.Key.ToString(), Seen.Contains(Item.Key));
					Seen.Add(Item.Key);
				}
			}
			TestTrue("like this", Seen.Contains("HeadItem.Crown") && Seen.Contains("Extra.Gloves"));
		});

		It("go up with how special something is", [this]()
		{
			const FWallet Wallet;
			TestEqual("free", Wallet.PriceOf(EWardrobe::HeadItem, "Cap"), 0);
			TestEqual("common", Wallet.PriceOf(EWardrobe::Hair, "Spiky"), Money().Common);
			TestEqual("nice", Wallet.PriceOf(EWardrobe::Boots, "HighTop"), Money().Nice);
			TestEqual("best", Wallet.PriceOf(EWardrobe::HeadItem, "Crown"), Money().Best);
			TestTrue("in that order", 0 < Money().Common && Money().Common < Money().Nice && Money().Nice < Money().Best);
		});
	});

	Describe("a wallet", [this]()
	{
		It("counts what is on that is not theirs, each thing once", [this]()
		{
			FAppearance Look = Fancy();
			Look.HeadItems[2].Item = "Crown";
			Look.bGloves = true;
			const TArray<FWardrobePick> Wanted = FWallet().Missing(Look);
			TestEqual("things", Wanted.Num(), 4);
			TestTrue("gloves too", Wanted.Contains(FWardrobePick{EWardrobe::Extra, "Gloves"}));
			TestEqual("price", FWallet().PriceOf(Wanted), Money().Best + Money().Nice + Money().Common * 2);
		});

		It("buys things for good", [this]()
		{
			FWallet Wallet;
			Wallet.Earn(Money().Best + 60);
			TestTrue("bought", Wallet.Buy({{EWardrobe::HeadItem, "Crown"}}));
			TestEqual("change", Wallet.GetCoins(), 60);
			TestTrue("theirs", Wallet.Owns(EWardrobe::HeadItem, "Crown"));
			TestEqual("nothing more to pay", Wallet.PriceOf(EWardrobe::HeadItem, "Crown"), 0);
			TestFalse("and only that", Wallet.Owns(EWardrobe::HeadItem, "Halo"));
		});

		It("buys all of them or none", [this]()
		{
			FWallet Wallet;
			Wallet.Earn(Money().Best);
			TestFalse("too dear together", Wallet.Buy(Wallet.Missing(Fancy())));
			TestEqual("nothing spent", Wallet.GetCoins(), Money().Best);
			TestEqual("nothing got", Wallet.Missing(Fancy()).Num(), 3);
			Wallet.Earn(Money().Nice + Money().Common);
			TestTrue("enough to the coin", Wallet.Buy(Wallet.Missing(Fancy())));
			TestEqual("all spent", Wallet.GetCoins(), 0);
			TestTrue("all got", Wallet.Missing(Fancy()).IsEmpty());
		});

		It("swaps what is not theirs for something that is", [this]()
		{
			FWallet Wallet;
			Wallet.Earn(Money().Nice);
			Wallet.Buy({{EWardrobe::Boots, "HighTop"}});
			FAppearance Look = Fancy();
			Look.bGloves = true;
			Look.Number = 77;
			Wallet.TakeBack(Look);
			TestTrue("nothing missing", Wallet.Missing(Look).IsEmpty());
			TestTrue("the usual hair", Look.Hair == Home.Hair);
			TestTrue("no hat, no gloves", Look.HeadItems[0].Item.IsNone() && !Look.bGloves);
			TestTrue("but what they bought", Look.Boots == FName("HighTop"));
			TestEqual("and the rest as it was", Look.Number, 77);
		});

		It("never leaves anything missing, whatever the look", [this]()
		{
			FRandomStream Dice(21);
			for (int32 Try = 0; Try < 100; ++Try)
			{
				FAppearance Look = Looks::Random(Dice);
				FWallet().TakeBack(Look);
				TestTrue("all theirs", FWallet().Missing(Look).IsEmpty());
				FAppearance Tidied = Look;
				Tidied.Tidy();
				TestTrue("and tidy", Tidied == Look);
			}
		});

		It("only rolls looks that they could wear", [this]()
		{
			FWallet Wallet;
			Wallet.Earn(Money().Best);
			Wallet.Buy({{EWardrobe::HeadItem, "Crown"}});
			FRandomStream Dice(22);
			bool bCrown = false;
			for (int32 Try = 0; Try < 200; ++Try)
			{
				const FAppearance Look = Looks::Random(Dice, &Wallet);
				TestTrue("all theirs", Wallet.Missing(Look).IsEmpty());
				bCrown |= Look.HeadItems[0].Item == FName("Crown");
			}
			TestTrue("what they bought comes up too", bCrown);
		});

		It("counts one first win a day, and is not fooled by turning the clock back", [this]()
		{
			FWallet Wallet;
			const FDateTime Evening(2026, 12, 26, 21, 30);
			TestTrue("the first ever", Wallet.IsFirstWinOn(Evening));
			Wallet.NoteWin(Evening);
			TestFalse("an hour later", Wallet.IsFirstWinOn(Evening + FTimespan::FromHours(1.0)));
			TestTrue("after midnight", Wallet.IsFirstWinOn(Evening + FTimespan::FromHours(3.0)));
			TestFalse("yesterday", Wallet.IsFirstWinOn(Evening - FTimespan::FromDays(1.0)));
			Wallet.NoteWin(Evening - FTimespan::FromDays(5.0));
			TestFalse("nor after winning in the past", Wallet.IsFirstWinOn(Evening));
		});
	});

	Describe("saving", [this]()
	{
		BeforeEach([]() { UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0); });
		AfterEach([]() { UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0); });

		It("keeps the coins, what they bought and when they won", [this]()
		{
			const FDateTime Now(2026, 12, 26, 12, 0);
			ULockerSave* Save = ULockerSave::Load();
			TestEqual("starts with nothing", Save->Wallet.GetCoins(), 0);
			Save->Wallet.Earn(Money().Common + 45);
			Save->Wallet.Buy({{EWardrobe::Hair, "Spiky"}});
			Save->Wallet.NoteWin(Now);
			Save->Worn.Hair = "Spiky";
			TestTrue("written", Save->Store());

			const ULockerSave* Back = ULockerSave::Load();
			TestEqual("coins", Back->Wallet.GetCoins(), 45);
			TestTrue("bought", Back->Wallet.Owns(EWardrobe::Hair, "Spiky"));
			TestTrue("still wearing it", Back->Worn.Hair == FName("Spiky"));
			TestFalse("won today", Back->Wallet.IsFirstWinOn(Now));
		});

		It("takes back what is not paid for from somebody who had everything for free", [this]()
		{
			// As a file from then was: the same object, without the properties that have come since.
			ULockerSave* Old = NewObject<ULockerSave>();
			Old->Worn = Fancy();
			Old->Worn.ShirtColour = FColor(12, 34, 56);
			Old->Presets.SetNum(ULockerSave::PresetCount);
			Old->Presets[1] = {true, Fancy()};
			TestTrue("written", Old->Store());

			ULockerSave* Now = ULockerSave::Load();
			TestTrue("worn", Now->Wallet.Missing(Now->Worn).IsEmpty());
			TestTrue("the colours are free", Now->Worn.ShirtColour == FColor(12, 34, 56));
			TestTrue("kept looks too", Now->Presets[1].bUsed && Now->Wallet.Missing(Now->Presets[1].Look).IsEmpty());

			// From here on, a look can be kept to save up for.
			Now->Presets[2] = {true, Fancy()};
			Now->Store();
			TestTrue("left alone", ULockerSave::Load()->Presets[2].Look == Fancy());
		});
	});

	Describe("buying a lookalike in the shop", [this]()
	{
		BeforeEach([]() { UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0); });
		AfterEach([]() { UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0); });

		It("adds them to the presets, in the first empty one", [this]()
		{
			ULockerSave* Save = ULockerSave::Load();
			Save->Presets[0] = {true, Fancy()};
			TestFalse("not without the coins", Save->BuyLookalike("Viking"));
			TestFalse("nor is anything kept", Save->Presets[1].bUsed);
			Save->Wallet.Earn(Money().Star * 2);
			TestTrue("bought", Save->BuyLookalike("Viking"));
			TestTrue("written", Save->Store());

			const ULockerSave* Back = ULockerSave::Load();
			TestTrue("theirs", Back->Wallet.Owns(EWardrobe::Lookalike, "Viking"));
			TestTrue("what was kept is still there", Back->Presets[0].Look == Fancy());
			TestTrue("next to it", Back->Presets[1].bUsed && Back->Presets[1].Look == Lookalikes::LookOf("Viking"));
			TestFalse("and only once", Back->Presets[2].bUsed);

			TestFalse("not sold twice", Save->BuyLookalike("Viking"));
			TestEqual("nor paid for twice", Save->Wallet.GetCoins(), Money().Star);
		});

		It("makes room when the presets are full, rather than losing one", [this]()
		{
			ULockerSave* Save = ULockerSave::Load();
			for (FSavedLook& Preset : Save->Presets)
			{
				Preset = {true, Fancy()};
			}
			Save->Wallet.Earn(Money().Star);
			TestTrue("bought", Save->BuyLookalike("Viking"));
			Save->Store();
			const ULockerSave* Back = ULockerSave::Load();
			TestEqual("one more", Back->Presets.Num(), ULockerSave::PresetCount + 1);
			TestTrue("at the end", Back->Presets.Last().Look == Lookalikes::LookOf("Viking"));
			TestTrue("the others as they were", Back->Presets[ULockerSave::PresetCount - 1].Look == Fancy());
		});

		It("knows which looks can be had back", [this]()
		{
			ULockerSave* Save = ULockerSave::Load();
			TestTrue("what everybody starts in", Save->IsKept(Save->Worn));
			TestFalse("not one that is only worn", Save->IsKept(Fancy()));
			Save->Presets[3] = {true, Fancy()};
			TestTrue("one in a preset", Save->IsKept(Fancy()));
		});
	});

	Describe("a lookalike", [this]()
	{
		It("is made of things there are, and is recognised by them", [this]()
		{
			for (const FWardrobeItem& Person : Wardrobe::Items(EWardrobe::Lookalike))
			{
				const FAppearance Look = Lookalikes::LookOf(Person.Id);
				FAppearance Same = Look;
				Same.ForEachStyle([this, &Person](EWardrobe Kind, FName& Style)
				{
					TestTrue(FString::Printf(TEXT("%s wears %s"), *Person.Id.ToString(), *Style.ToString()), Style.IsNone() || Wardrobe::Find(Kind, Style));
				});
				TestFalse(Person.Id.ToString() + TEXT(" is somebody"), Look == Looks::Default(EFootballTeam::Home));
				TestEqual("recognised", Lookalikes::Behind(Look), Person.Id);
				Same.Number = 99;
				Same.ShirtColour = FColor::Magenta;
				Same.Mouth.Style = "Kiss";
				TestEqual("in another kit too", Lookalikes::Behind(Same), Person.Id);
				Same.Hair = "Bob";
				TestTrue("but not with other hair", Lookalikes::Behind(Same).IsNone());

				const TOptional<FAppearance> Read = LookCode::Read(LookCode::Write(Look));
				TestTrue("survives being sent to a friend", Read && *Read == Look);
			}
			for (const EFootballTeam Team : {EFootballTeam::Home, EFootballTeam::Away})
			{
				TestTrue("nobody starts as one", Lookalikes::Behind(Looks::Default(Team)).IsNone());
			}
		});

		It("costs one price for everything they wear, which is theirs from then on", [this]()
		{
			for (const FWardrobeItem& Person : Wardrobe::Items(EWardrobe::Lookalike))
			{
				const FAppearance Look = Lookalikes::LookOf(Person.Id);
				FWallet Wallet;
				const TArray<FWardrobePick> Wanted = Wallet.Missing(Look);
				TestTrue(Person.Id.ToString(), Wanted == TArray<FWardrobePick>{{EWardrobe::Lookalike, Person.Id}});
				const int32 Price = Wallet.PriceOf(Wanted);
				TestEqual("price", Price, Person.Price == EPrice::Legend ? Money().Legend : Money().Star);
				Wallet.Earn(Price - 1);
				TestFalse("not a coin less", Wallet.Buy(Wanted));
				Wallet.Earn(1);
				TestTrue("bought", Wallet.Buy(Wanted));
				TestTrue("all of it theirs", Wallet.Missing(Look).IsEmpty() && Wallet.Owns(EWardrobe::Hair, Look.Hair) && Wallet.Owns(EWardrobe::Mouth, Look.Mouth.Style));
				FAppearance Kept = Look;
				Wallet.TakeBack(Kept);
				TestTrue("and stays on", Kept == Look);
			}
		});

		It("still costs the same with all the pieces bought already", [this]()
		{
			FWallet Wallet;
			Wallet.Earn(1000000);
			const FAppearance Look = Lookalikes::LookOf("Wizard");
			Wallet.Buy({{EWardrobe::Hair, Look.Hair}, {EWardrobe::Beard, Look.Beard}, {EWardrobe::Extra, "Armband"}});
			TestEqual("price", Wallet.PriceOf(Wallet.Missing(Look)), Money().Legend);
			FAppearance Taken = Look;
			Wallet.TakeBack(Taken);
			TestTrue("and is not worn before that", Wallet.Missing(Taken).IsEmpty());
		});

		It("does not bring what has been put on over it", [this]()
		{
			FAppearance Look = Lookalikes::LookOf("Maestro");
			Looks::PutOn(Look.HeadItems[0], EWardrobe::HeadItem, "Crown");
			const TArray<FWardrobePick> Wanted = FWallet().Missing(Look);
			TestEqual("two things", Wanted.Num(), 2);
			TestEqual("price", FWallet().PriceOf(Wanted), Money().Star + Money().Best);
		});
	});
}

#endif
