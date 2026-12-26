#include "Components/SkeletalMeshComponent.h"
#include "Core/FootballLook.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Locker/Appearance.h"
#include "Locker/LockerSave.h"
#include "Locker/LockerSession.h"
#include "Locker/Wardrobe.h"
#include "Misc/AutomationTest.h"
#include "Player/FootballerClips.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FLockerSpec, "JustFootball.Locker",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	const FAppearance Home = Looks::Default(EFootballTeam::Home);

	static FString NameOf(EWardrobe Kind, FName Id)
	{
		return FString::Printf(TEXT("kind %d, %s"), static_cast<int32>(Kind), *Id.ToString());
	}
END_DEFINE_SPEC(FLockerSpec)

void FLockerSpec::Define()
{
	Describe("the wardrobe", [this]()
	{
		It("has a model for everything that is worn", [this]()
		{
			for (const EWardrobe Kind : {EWardrobe::Ears, EWardrobe::Nose, EWardrobe::Hair, EWardrobe::Beard, EWardrobe::HeadItem, EWardrobe::FaceItem, EWardrobe::BodyItem})
			{
				for (const FWardrobeItem& Item : Wardrobe::Items(Kind))
				{
					for (const FWardrobeItem& Jaw : Wardrobe::Items(EWardrobe::Jaw))
					{
						TestNotNull(NameOf(Kind, Item.Id), Wardrobe::LoadPiece(Kind, Item.Id, Jaw.Id));
					}
				}
			}
			for (const EWardrobe Kind : {EWardrobe::Shirt, EWardrobe::Shorts, EWardrobe::Socks, EWardrobe::Boots, EWardrobe::Knees})
			{
				for (const FWardrobeItem& Item : Wardrobe::Items(Kind))
				{
					const USkeletalMesh* Part = Wardrobe::LoadPart(Kind, Item.Id);
					if (TestNotNull(NameOf(Kind, Item.Id), Part))
					{
						TestTrue("bends with the same bones as the clips", Part->GetSkeleton() == FootballerClips::Load("Rise")->GetSkeleton());
					}
				}
			}
		});

		It("lists each thing once, with a name", [this]()
		{
			for (const EWardrobe Kind : Wardrobe::Kinds)
			{
				TSet<FName> Seen;
				for (const FWardrobeItem& Item : Wardrobe::Items(Kind))
				{
					TestFalse(NameOf(Kind, Item.Id) + TEXT(" is listed twice"), Seen.Contains(Item.Id));
					TestFalse(NameOf(Kind, Item.Id) + TEXT(" has no name"), Item.Name.IsEmpty() || Item.Id.IsNone());
					Seen.Add(Item.Id);
				}
				TestTrue("there is a choice", Seen.Num() > 1);
			}
		});

		It("gives an item as many colours as its model can show", [this]()
		{
			for (const EWardrobe Kind : {EWardrobe::HeadItem, EWardrobe::FaceItem, EWardrobe::BodyItem})
			{
				for (const FWardrobeItem& Item : Wardrobe::Items(Kind))
				{
					const UStaticMesh* Model = Wardrobe::LoadPiece(Kind, Item.Id);
					const bool bSecond = Model && Model->GetMaterialIndex("B") != INDEX_NONE;
					TestEqual(NameOf(Kind, Item.Id), Item.Colours.Num(), bSecond ? 2 : 1);
				}
			}
		});

		It("finds nothing for none, or for something it has never heard of", [this]()
		{
			TestNull("none", Wardrobe::Find(EWardrobe::Hair, NAME_None));
			TestNull("unknown", Wardrobe::Find(EWardrobe::Hair, "Hedgehog"));
			TestNull("no model either", Wardrobe::LoadPiece(EWardrobe::Hair, "Hedgehog"));
		});
	});

	Describe("a look", [this]()
	{
		It("starts out tidy for both teams, and different", [this]()
		{
			for (const EFootballTeam Team : {EFootballTeam::Home, EFootballTeam::Away})
			{
				const FAppearance Look = Looks::Default(Team);
				FAppearance Tidied = Look;
				Tidied.Tidy();
				TestTrue("nothing to tidy", Tidied == Look);
			}
			TestFalse("not the same", Home == Looks::Default(EFootballTeam::Away));
		});

		It("is pulled back into range when tidied", [this]()
		{
			FAppearance Look = Home;
			Look.Height = 40.f;
			Look.Build = NAN;
			Look.FadeAt = -3.f;
			Look.Number = 1000;
			Look.Eyes.Fit.Width = -9.f;
			Look.HeadItems[1].Fit.Turn = 2.f;
			Look.SocksOn = static_cast<ESides>(200);
			Look.Skin.A = 0;
			Look.Tidy();
			TestEqual("height", Look.Height, 1.f);
			TestEqual("build", Look.Build, 0.f);
			TestEqual("fade", Look.FadeAt, 0.f);
			TestEqual("number", Look.Number, 99);
			TestEqual("eyes", Look.Eyes.Fit.Width, -1.f);
			TestEqual("hat", Look.HeadItems[1].Fit.Turn, 1.f);
			TestTrue("socks", Look.SocksOn == ESides::Both);
			TestEqual("skin is solid", static_cast<int32>(Look.Skin.A), 255);
		});

		It("swaps things that do not exist for things that do", [this]()
		{
			FAppearance Look = Home;
			Look.Hair = "Hedgehog";
			Look.Shirt = "Tuxedo";
			Look.HeadItems[2].Item = "Bucket";
			Look.Tidy();
			TestTrue("hair can be left off", Look.Hair.IsNone());
			TestTrue("a shirt cannot", Look.Shirt == Wardrobe::Items(EWardrobe::Shirt)[0].Id);
			TestTrue("hats can", Look.HeadItems[2].Item.IsNone());
		});

		It("is always tidy when picked at random, and not always the same", [this]()
		{
			FRandomStream Dice(7);
			const FAppearance First = Looks::Random(Dice);
			bool bChanged = false;
			for (int32 Try = 0; Try < 200; ++Try)
			{
				const FAppearance Look = Looks::Random(Dice);
				FAppearance Tidied = Look;
				Tidied.Tidy();
				TestTrue("tidy", Tidied == Look);
				bChanged |= !(Look == First);
			}
			TestTrue("changes", bChanged);
		});
	});

	Describe("the rival", [this]()
	{
		It("keeps its own kit when that is easy to tell apart", [this]()
		{
			TestTrue("red against blue", Looks::RivalOf(Home) == Looks::Default(EFootballTeam::Away));
		});

		It("changes kit when the player is wearing something like it", [this]()
		{
			for (const FColor& Shirt : {Looks::Default(EFootballTeam::Away).ShirtColour, FColor(235, 60, 30), FColor(200, 20, 60)})
			{
				FAppearance Player = Home;
				Player.ShirtColour = Shirt;
				const FAppearance Rival = Looks::RivalOf(Player);
				const int32 Gap = FMath::Abs(Rival.ShirtColour.R - Shirt.R) + FMath::Abs(Rival.ShirtColour.G - Shirt.G) + FMath::Abs(Rival.ShirtColour.B - Shirt.B);
				TestTrue(FString::Printf(TEXT("told apart by %d"), Gap), Gap > 200);
				TestFalse("number shows up on the shirt", Rival.NumberColour == Rival.ShirtColour);
			}
		});
	});

	Describe("a code", [this]()
	{
		It("gives back exactly the look it was made from", [this]()
		{
			FRandomStream Dice(3);
			for (int32 Try = 0; Try < 50; ++Try)
			{
				FAppearance Look = Looks::Random(Dice);
				Look.HeadItems[2] = Look.HeadItems[0];
				Look.HeadItems[2].Fit.Turn = Dice.FRandRange(-1.f, 1.f);
				Look.Mouth.Fit.Across = Dice.FRandRange(-1.f, 1.f);
				Look.KneesOn = ESides::Left;
				Look.Hair = Try % 2 ? Look.Hair : NAME_None;
				Look.Tidy();
				const FString Code = LookCode::Write(Look);
				TestTrue(FString::Printf(TEXT("short enough to send: %d"), Code.Len()), Code.Len() < 1900);
				const TOptional<FAppearance> Back = LookCode::Read(Code);
				if (TestTrue("can be read", Back.IsSet()))
				{
					TestTrue("same colours and styles", Back->Hair == Look.Hair && Back->ShirtColour == Look.ShirtColour && Back->HeadItems[2].Item == Look.HeadItems[2].Item && Back->KneesOn == Look.KneesOn);
					TestNearlyEqual("same fit", Back->HeadItems[2].Fit.Turn, Look.HeadItems[2].Fit.Turn, 1e-4f);
					TestNearlyEqual("same mouth", Back->Mouth.Fit.Across, Look.Mouth.Fit.Across, 1e-4f);
				}
			}
		});

		It("puts up with spaces round it", [this]()
		{
			TestTrue("read", LookCode::Read(TEXT("  \n") + LookCode::Write(Home) + TEXT(" \r\n")).IsSet());
		});

		It("is refused if it is damaged or was never one", [this]()
		{
			const FString Good = LookCode::Write(Home);
			TestFalse("empty", LookCode::Read(FString()).IsSet());
			TestFalse("just words", LookCode::Read(TEXT("hello")).IsSet());
			TestFalse("only the start", LookCode::Read(TEXT("JF1:")).IsSet());
			TestFalse("cut short", LookCode::Read(Good.Left(Good.Len() / 2)).IsSet());
			TestFalse("another game's", LookCode::Read(TEXT("JV2:") + Good.RightChop(4)).IsSet());
			TestFalse("scrambled", LookCode::Read(Good.Left(20) + TEXT("AAAAAAAAAAAA") + Good.RightChop(32)).IsSet());
		});
	});

	Describe("a visit to the locker", [this]()
	{
		It("undoes and redoes each change", [this]()
		{
			FLockerSession Session(Home);
			Session.Change([](FAppearance& Look) { Look.Hair = "Afro"; });
			Session.Change([](FAppearance& Look) { Look.Number = 7; });
			Session.Undo();
			TestEqual("number is back", Session.Get().Number, Home.Number);
			TestTrue("hair is not", Session.Get().Hair == FName("Afro"));
			Session.Undo();
			TestTrue("back to the start", Session.Get() == Home && !Session.CanUndo());
			Session.Redo();
			Session.Redo();
			TestTrue("all the way forward", Session.Get().Number == 7 && !Session.CanRedo());
		});

		It("undoes the whole of a drag at once, but not two drags", [this]()
		{
			FLockerSession Session(Home);
			for (const float Height : {0.1f, 0.2f, 0.3f})
			{
				Session.Change([Height](FAppearance& Look) { Look.Height = Height; }, "Height");
			}
			Session.FinishStep();
			Session.Change([](FAppearance& Look) { Look.Height = 0.9f; }, "Height");
			Session.Undo();
			TestEqual("the second drag", Session.Get().Height, 0.3f);
			Session.Undo();
			TestEqual("the first", Session.Get().Height, Home.Height);
		});

		It("forgets what was undone once something else is changed", [this]()
		{
			FLockerSession Session(Home);
			Session.Change([](FAppearance& Look) { Look.Number = 7; });
			Session.Undo();
			Session.Change([](FAppearance& Look) { Look.Number = 8; });
			TestFalse("nothing to redo", Session.CanRedo());
		});

		It("takes no notice of a change that changes nothing", [this]()
		{
			FLockerSession Session(Home);
			Session.Change([this](FAppearance& Look) { Look.Number = Home.Number; });
			TestFalse("nothing to undo", Session.CanUndo());
			TestFalse("nothing to save", Session.IsUnsaved());
		});

		It("knows whether there is anything to save", [this]()
		{
			FLockerSession Session(Home);
			Session.Change([](FAppearance& Look) { Look.Number = 7; });
			TestTrue("changed", Session.IsUnsaved());
			Session.Undo();
			TestFalse("changed back", Session.IsUnsaved());
			Session.Redo();
			Session.MarkSaved();
			TestFalse("saved", Session.IsUnsaved());
		});
	});

	Describe("saving", [this]()
	{
		BeforeEach([]() { UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0); });
		AfterEach([]() { UGameplayStatics::DeleteGameInSlot(ULockerSave::FileName(), 0); });

		It("never touches the player's own file while testing", [this]()
		{
			TestEqual("file", ULockerSave::FileName(), FString(TEXT("LockerTest")));
		});

		It("starts with the default look and empty presets", [this]()
		{
			const ULockerSave* Save = ULockerSave::Load();
			TestTrue("default", Save->Worn == Home);
			TestEqual("presets", Save->Presets.Num(), ULockerSave::PresetCount);
			TestFalse("empty", Save->Presets[0].bUsed);
		});

		It("remembers what was worn and kept", [this]()
		{
			FRandomStream Dice(11);
			ULockerSave* Save = ULockerSave::Load();
			Save->Worn = Looks::Random(Dice, &Save->Wallet);
			Save->Presets[4].bUsed = true;
			Save->Presets[4].Look = Looks::Random(Dice);
			TestTrue("written", Save->Store());
			const ULockerSave* Back = ULockerSave::Load();
			TestTrue("worn", Back->Worn == Save->Worn);
			TestTrue("kept", Back->Presets[4].bUsed && Back->Presets[4].Look == Save->Presets[4].Look);
			TestFalse("the others are still empty", Back->Presets[3].bUsed);
		});
	});
}

#endif
