#include "Locker/Wardrobe.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"

#define LOCTEXT_NAMESPACE "JustFootball"

namespace
{
	const FColor Red(226, 45, 40);
	const FColor Orange(255, 140, 30);
	const FColor Gold(255, 200, 40);
	const FColor Green(50, 170, 80);
	const FColor Sky(70, 175, 245);
	const FColor Blue(25, 90, 220);
	const FColor Navy(28, 38, 74);
	const FColor Purple(130, 70, 210);
	const FColor Pink(250, 130, 180);
	const FColor Brown(120, 74, 44);
	const FColor Tan(222, 178, 128);
	const FColor Ivory(245, 236, 214);
	const FColor White(245, 245, 248);
	const FColor Grey(150, 156, 170);
	const FColor Black(28, 28, 34);

	const FName Head = "head";
	const FName Chest = "spine_05";
	const FName Hips = "pelvis";

	struct FShelves
	{
		TMap<EWardrobe, TArray<FWardrobeItem>> All;

		FShelves()
		{
			Drawn(EWardrobe::Jaw, 0, {{"Default", LOCTEXT("JawDefault", "Default")}, {"Round", LOCTEXT("JawRound", "Round")}, {"Square", LOCTEXT("JawSquare", "Square")}, {"Sharp", LOCTEXT("JawSharp", "Sharp")}});
			Worn(EWardrobe::Ears, {{"Round", LOCTEXT("EarsRound", "Round")}, {"Big", LOCTEXT("EarsBig", "Big")}, {"Pointy", LOCTEXT("EarsPointy", "Pointy")}});
			Worn(EWardrobe::Nose, {{"Button", LOCTEXT("NoseButton", "Button")}, {"Tiny", LOCTEXT("NoseTiny", "Tiny")}, {"Wide", LOCTEXT("NoseWide", "Wide")}, {"Pointy", LOCTEXT("NosePointy", "Pointy")}, {"Long", LOCTEXT("NoseLong", "Long")}});

			// In the order they are drawn in by draw_textures.py.
			Drawn(EWardrobe::Eyes, 0, {
				{"Bright", LOCTEXT("EyesBright", "Bright")}, {"Dots", LOCTEXT("EyesDots", "Dots")}, {"Tall", LOCTEXT("EyesTall", "Tall")}, {"Coloured", LOCTEXT("EyesColoured", "Sparkly")}, {"Round", LOCTEXT("EyesRound", "Round")},
				{"Lashes", LOCTEXT("EyesLashes", "Lashes")}, {"Sleepy", LOCTEXT("EyesSleepy", "Sleepy")}, {"Angry", LOCTEXT("EyesAngry", "Fierce")}, {"Worried", LOCTEXT("EyesWorried", "Worried")}, {"Cat", LOCTEXT("EyesCat", "Cat")},
				{"Narrow", LOCTEXT("EyesNarrow", "Narrow")}, {"Happy", LOCTEXT("EyesHappy", "Happy")}, {"Closed", LOCTEXT("EyesClosed", "Calm")}, {"Squeezed", LOCTEXT("EyesSqueezed", "Squeezed")}, {"Crosses", LOCTEXT("EyesCrosses", "Crosses")},
				{"Hearts", LOCTEXT("EyesHearts", "Hearts")}, {"Stars", LOCTEXT("EyesStars", "Stars")}, {"Swirls", LOCTEXT("EyesSwirls", "Swirls")}});
			Drawn(EWardrobe::Brows, 24, {
				{"Arched", LOCTEXT("BrowsArched", "Arched")}, {"Straight", LOCTEXT("BrowsStraight", "Straight")}, {"Bushy", LOCTEXT("BrowsBushy", "Bushy")}, {"Thin", LOCTEXT("BrowsThin", "Thin")},
				{"Swoosh", LOCTEXT("BrowsSwoosh", "Swoosh")}, {"Dots", LOCTEXT("BrowsDots", "Dots")}, {"Slit", LOCTEXT("BrowsSlit", "Slit")}});
			Drawn(EWardrobe::Mouth, 32, {
				{"Smile", LOCTEXT("MouthSmile", "Smile")}, {"Flat", LOCTEXT("MouthFlat", "Flat")}, {"Little", LOCTEXT("MouthLittle", "Little")}, {"Smirk", LOCTEXT("MouthSmirk", "Smirk")},
				{"Frown", LOCTEXT("MouthFrown", "Frown")}, {"Grin", LOCTEXT("MouthGrin", "Grin")}, {"Laugh", LOCTEXT("MouthLaugh", "Laugh")}, {"Shout", LOCTEXT("MouthShout", "Shout")},
				{"Gasp", LOCTEXT("MouthGasp", "Gasp")}, {"Tongue", LOCTEXT("MouthTongue", "Tongue")}, {"Gritted", LOCTEXT("MouthGritted", "Gritted")}, {"Cat", LOCTEXT("MouthCat", "Cat")},
				{"Fangs", LOCTEXT("MouthFangs", "Fangs")}, {"Wavy", LOCTEXT("MouthWavy", "Wavy")}, {"Kiss", LOCTEXT("MouthKiss", "Kiss")}, {"Gap", LOCTEXT("MouthGap", "Gap")}});
			Drawn(EWardrobe::Cheeks, 48, {
				{"Blush", LOCTEXT("CheeksBlush", "Blush")}, {"Dashes", LOCTEXT("CheeksDashes", "Dashes")}, {"Band", LOCTEXT("CheeksBand", "Band")}, {"Freckles", LOCTEXT("CheeksFreckles", "Freckles")},
				{"Whiskers", LOCTEXT("CheeksWhiskers", "Whiskers")}, {"Swirls", LOCTEXT("CheeksSwirls", "Swirls")}, {"Hearts", LOCTEXT("CheeksHearts", "Hearts")}, {"Paint", LOCTEXT("CheeksPaint", "Face Paint")}});

			Worn(EWardrobe::Hair, {
				{"Mop", LOCTEXT("HairMop", "Mop")}, {"Curls", LOCTEXT("HairCurls", "Curls")}, {"Buzz", LOCTEXT("HairBuzz", "Buzz Cut")}, {"Spiky", LOCTEXT("HairSpiky", "Spiky")}, {"Quiff", LOCTEXT("HairQuiff", "Quiff")},
				{"SidePart", LOCTEXT("HairSidePart", "Side Part")}, {"Swoop", LOCTEXT("HairSwoop", "Swoop")}, {"Mohawk", LOCTEXT("HairMohawk", "Mohawk")}, {"FlatTop", LOCTEXT("HairFlatTop", "Flat Top")}, {"Afro", LOCTEXT("HairAfro", "Afro")},
				{"Dreads", LOCTEXT("HairDreads", "Dreads")}, {"Bowl", LOCTEXT("HairBowl", "Bowl Cut")}, {"Bob", LOCTEXT("HairBob", "Bob")}, {"Long", LOCTEXT("HairLong", "Long")}, {"Ponytail", LOCTEXT("HairPonytail", "Ponytail")},
				{"Bun", LOCTEXT("HairBun", "Top Knot")}, {"Bunches", LOCTEXT("HairBunches", "Bunches")}});
			Worn(EWardrobe::Beard, {{"Moustache", LOCTEXT("BeardMoustache", "Moustache")}, {"Handlebar", LOCTEXT("BeardHandlebar", "Handlebar")}, OnJaw(Item("Goatee", LOCTEXT("BeardGoatee", "Goatee"), {})), OnJaw(Item("Full", LOCTEXT("BeardFull", "Full Beard"), {})), OnJaw(Item("Big", LOCTEXT("BeardBig", "Big Beard"), {}))});

			Worn(EWardrobe::HeadItem, {
				Hat("Cap", LOCTEXT("HeadCap", "Cap"), {White, Red}), Hat("Beanie", LOCTEXT("HeadBeanie", "Bobble Hat"), {Blue, White}), Hat("BucketHat", LOCTEXT("HeadBucket", "Bucket Hat"), {Green, White}),
				Item("Headband", LOCTEXT("HeadHeadband", "Headband"), {White}), Item("Headphones", LOCTEXT("HeadHeadphones", "Headphones"), {White, Black}), Shiny("Crown", LOCTEXT("HeadCrown", "Crown"), {Gold, Red}),
				Hat("TopHat", LOCTEXT("HeadTopHat", "Top Hat"), {Black, Red}), Hat("CowboyHat", LOCTEXT("HeadCowboy", "Cowboy Hat"), {Brown, Tan}), Hat("SantaHat", LOCTEXT("HeadSanta", "Santa Hat"), {Red}),
				Item("PartyHat", LOCTEXT("HeadParty", "Party Hat"), {Pink, Gold}), Hat("VikingHelmet", LOCTEXT("HeadViking", "Viking Helmet"), {Grey, Ivory}), Item("CatEars", LOCTEXT("HeadCat", "Cat Ears"), {Black, Pink}),
				Item("BunnyEars", LOCTEXT("HeadBunny", "Bunny Ears"), {White, Pink}), Item("Horns", LOCTEXT("HeadHorns", "Horns"), {Red}), Shiny("Halo", LOCTEXT("HeadHalo", "Halo"), {Gold}), Item("Bow", LOCTEXT("HeadBow", "Bow"), {Pink, White})});
			Worn(EWardrobe::FaceItem, {
				Item("RoundGlasses", LOCTEXT("FaceRound", "Round Glasses"), {Black}), Item("Sunglasses", LOCTEXT("FaceSun", "Sunglasses"), {Black}), Item("StarGlasses", LOCTEXT("FaceStar", "Star Glasses"), {Pink, Gold}),
				Item("Eyepatch", LOCTEXT("FaceEyepatch", "Eyepatch"), {Black}), Item("ClownNose", LOCTEXT("FaceClown", "Clown Nose"), {Red}), Item("Plaster", LOCTEXT("FacePlaster", "Plaster"), {Tan, Ivory}),
				OnJaw(Item("NinjaMask", LOCTEXT("FaceNinja", "Ninja Mask"), {Navy})), Shiny("Whistle", LOCTEXT("FaceWhistle", "Whistle"), {Grey})});
			Worn(EWardrobe::BodyItem, {
				Item("Scarf", LOCTEXT("BodyScarf", "Scarf"), {Red, White}, Chest), Back("Cape", LOCTEXT("BodyCape", "Cape"), {Red}, Chest), Back("Wings", LOCTEXT("BodyWings", "Wings"), {White}, Chest),
				Back("Backpack", LOCTEXT("BodyBackpack", "Backpack"), {Orange, Navy}, Chest), Back("TurtleShell", LOCTEXT("BodyShell", "Turtle Shell"), {Green, Gold}, Chest), Item("Medal", LOCTEXT("BodyMedal", "Medal"), {Red}, Chest),
				Item("BowTie", LOCTEXT("BodyBowTie", "Bow Tie"), {Black, Red}, Chest), Back("FoxTail", LOCTEXT("BodyFoxTail", "Fox Tail"), {Orange}, Hips)});

			Drawn(EWardrobe::Pattern, 0, {
				{"Plain", LOCTEXT("PatternPlain", "Plain")}, {"Stripes", LOCTEXT("PatternStripes", "Stripes")}, {"Pinstripes", LOCTEXT("PatternPinstripes", "Pinstripes")}, {"Hoops", LOCTEXT("PatternHoops", "Hoops")},
				{"Halves", LOCTEXT("PatternHalves", "Halves")}, {"Quarters", LOCTEXT("PatternQuarters", "Quarters")}, {"Sash", LOCTEXT("PatternSash", "Sash")}, {"Centre", LOCTEXT("PatternCentre", "Centre Band")},
				{"Chest", LOCTEXT("PatternChest", "Chest Band")}, {"Checks", LOCTEXT("PatternChecks", "Checks")}, {"Sleeves", LOCTEXT("PatternSleeves", "Sleeves")}, {"Fade", LOCTEXT("PatternFade", "Fade")}, {"Chevron", LOCTEXT("PatternChevron", "Chevrons")}});
			Worn(EWardrobe::Shirt, {{"Short", LOCTEXT("ShirtShort", "Short Sleeves")}, {"Long", LOCTEXT("ShirtLong", "Long Sleeves")}, {"Vest", LOCTEXT("ShirtVest", "Vest")}});
			Worn(EWardrobe::Shorts, {{"Regular", LOCTEXT("ShortsRegular", "Regular")}, {"Short", LOCTEXT("ShortsShort", "Short")}, {"Long", LOCTEXT("ShortsLong", "Long")}, {"Mini", LOCTEXT("ShortsMini", "Super Short")}});
			Worn(EWardrobe::Socks, {{"Long", LOCTEXT("SocksLong", "Long")}, {"Crew", LOCTEXT("SocksCrew", "Crew")}, {"Ankle", LOCTEXT("SocksAnkle", "Ankle")}});
			Worn(EWardrobe::Boots, {{"Classic", LOCTEXT("BootsClassic", "Classic")}, {"HighTop", LOCTEXT("BootsHighTop", "High Tops")}, {"Trainers", LOCTEXT("BootsTrainers", "Trainers")}});
			Worn(EWardrobe::Knees, {{"Pads", LOCTEXT("KneesPads", "Pads")}, {"Sleeves", LOCTEXT("KneesSleeves", "Sleeves")}});
		}

		static FWardrobeItem Item(FName Id, const FText& Name, TArray<FColor> Colours, FName Bone = Head)
		{
			return {Id, Name, 0, MoveTemp(Colours), Bone};
		}

		static FWardrobeItem Hat(FName Id, const FText& Name, TArray<FColor> Colours)
		{
			FWardrobeItem Made = Item(Id, Name, MoveTemp(Colours));
			Made.bCoversHair = true;
			return Made;
		}

		static FWardrobeItem Back(FName Id, const FText& Name, TArray<FColor> Colours, FName Bone)
		{
			FWardrobeItem Made = Item(Id, Name, MoveTemp(Colours), Bone);
			Made.bOnBack = true;
			return Made;
		}

		static FWardrobeItem OnJaw(FWardrobeItem Made)
		{
			Made.bOnJaw = true;
			return Made;
		}

		static FWardrobeItem Shiny(FName Id, const FText& Name, TArray<FColor> Colours)
		{
			FWardrobeItem Made = Item(Id, Name, MoveTemp(Colours));
			Made.bShiny = true;
			return Made;
		}

		void Worn(EWardrobe Kind, TArray<FWardrobeItem> Things)
		{
			for (FWardrobeItem& Thing : Things)
			{
				Thing.Bone = Thing.Bone.IsNone() ? Head : Thing.Bone;
			}
			All.Add(Kind, MoveTemp(Things));
		}

		/** Things that are drawn rather than modelled, numbered from First. */
		void Drawn(EWardrobe Kind, int32 First, TArray<FWardrobeItem> Things)
		{
			for (FWardrobeItem& Thing : Things)
			{
				Thing.Index = First++;
			}
			All.Add(Kind, MoveTemp(Things));
		}
	};

	/** What the models of each kind are called before the item's own id. */
	const TCHAR* ModelPrefix(EWardrobe Kind)
	{
		switch (Kind)
		{
		case EWardrobe::Ears: return TEXT("Ears");
		case EWardrobe::Nose: return TEXT("Nose");
		case EWardrobe::Hair: return TEXT("Hair");
		case EWardrobe::Beard: return TEXT("Beard");
		case EWardrobe::HeadItem: return TEXT("Head");
		case EWardrobe::FaceItem: return TEXT("Face");
		case EWardrobe::BodyItem: return TEXT("Body");
		case EWardrobe::Shirt: return TEXT("Shirt");
		case EWardrobe::Shorts: return TEXT("Shorts");
		case EWardrobe::Socks: return TEXT("Socks");
		case EWardrobe::Boots: return TEXT("Boots");
		case EWardrobe::Knees: return TEXT("Knees");
		default: return nullptr;
		}
	}

	bool BendsWithBody(EWardrobe Kind)
	{
		return Kind == EWardrobe::Shirt || Kind == EWardrobe::Shorts || Kind == EWardrobe::Socks || Kind == EWardrobe::Boots || Kind == EWardrobe::Knees;
	}
}

TConstArrayView<FWardrobeItem> Wardrobe::Items(EWardrobe Kind)
{
	static const FShelves Shelves;
	return Shelves.All.FindChecked(Kind);
}

const FWardrobeItem* Wardrobe::Find(EWardrobe Kind, FName Id)
{
	return Items(Kind).FindByPredicate([Id](const FWardrobeItem& Item) { return Item.Id == Id; });
}

bool Wardrobe::IsOptional(EWardrobe Kind)
{
	switch (Kind)
	{
	case EWardrobe::Jaw:
	case EWardrobe::Eyes:
	case EWardrobe::Mouth:
	case EWardrobe::Pattern:
	case EWardrobe::Shirt:
	case EWardrobe::Shorts:
	case EWardrobe::Boots:
		return false;
	default:
		return true;
	}
}

UStaticMesh* Wardrobe::LoadPiece(EWardrobe Kind, FName Id, FName Jaw)
{
	const FWardrobeItem* Known = Find(Kind, Id);
	if (BendsWithBody(Kind) || !ModelPrefix(Kind) || !Known)
	{
		return nullptr;
	}
	FString Name = FString::Printf(TEXT("SM_%s_%s"), ModelPrefix(Kind), *Id.ToString());
	if (Known->bOnJaw && Find(EWardrobe::Jaw, Jaw) && Jaw != Items(EWardrobe::Jaw)[0].Id)
	{
		Name += TEXT("_") + Jaw.ToString();
	}
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Locker/%s.%s"), *Name, *Name));
}

USkeletalMesh* Wardrobe::LoadPart(EWardrobe Kind, FName Id)
{
	return BendsWithBody(Kind) && Find(Kind, Id) ? LoadPart(*FString::Printf(TEXT("%s_%s"), ModelPrefix(Kind), *Id.ToString())) : nullptr;
}

USkeletalMesh* Wardrobe::LoadPart(const TCHAR* Name)
{
	return LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Characters/Footballer/SKM_%s.SKM_%s"), Name, Name));
}

#undef LOCTEXT_NAMESPACE
