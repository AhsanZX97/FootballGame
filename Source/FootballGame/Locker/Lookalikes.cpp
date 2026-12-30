#include "Locker/Lookalikes.h"
#include "Locker/Appearance.h"
#include "Locker/Wardrobe.h"

namespace
{
	const FColor White(245, 245, 248);
	const FColor Black(28, 28, 34);
	const FColor Gold(255, 205, 60);

	struct FKitColours
	{
		FColor Shirt;
		FColor Trim;
		FColor Number;
		FColor Shorts;
		FColor Socks;
		FColor Boots;
		FColor BootTrim = White;
	};

	void Dress(FAppearance& Look, int32 Number, const FKitColours& Kit)
	{
		Look.Number = Number;
		Look.NumberColour = Kit.Number;
		Look.Pattern = "Plain";
		Look.ShirtColour = Look.ShirtSecond = Kit.Shirt;
		Look.ShirtTrim = Look.ShortsStripe = Kit.Trim;
		Look.ShortsColour = Kit.Shorts;
		Look.SockLeft = Look.SockRight = Kit.Socks;
		Look.SockTrim = Kit.Trim;
		Look.BootLeft = Look.BootRight = Kit.Boots;
		Look.BootTrim = Kit.BootTrim;
		Look.Soles = Black;
	}

	void Style(FAppearance& Look, const FColor& Skin, FName Hair, const FColor& HairColour, FName Beard = NAME_None)
	{
		Look.Skin = Skin;
		Look.Hair = Hair;
		Look.HairColour = Look.BeardColour = Look.Brows.Colour = HairColour;
		Look.Beard = Beard;
	}

	void Face(FAppearance& Look, FName Jaw, FName Eyes, const FColor& Iris, FName Brows, FName Nose, FName Mouth)
	{
		Look.Jaw = Jaw;
		Look.Eyes.Style = Eyes;
		Look.Eyes.Second = Iris;
		Look.Brows.Style = Brows;
		Look.Nose.Style = Nose;
		Look.Mouth.Style = Mouth;
	}

	const FColor BrownEyes(104, 66, 38);

	using FMake = void (*)(FAppearance&);

	/** The same ids as in Wardrobe.cpp. */
	const TMap<FName, FMake>& Makers()
	{
		static const TMap<FName, FMake> All = {
			{"Leaper", [](FAppearance& Look)
			{
				Style(Look, FColor(226, 170, 128), "Crop", FColor(40, 29, 25));
				Face(Look, "Square", "Bright", BrownEyes, "Swoosh", "Pointy", "Grin");
				Dress(Look, 7, {FColor(204, 18, 34), FColor(0, 118, 64), Gold, FColor(0, 104, 58), FColor(204, 18, 34), White, Gold});
				Look.Height = 0.5f;
				Look.Build = 0.6f;
				Look.bArmband = true;
			}},
			{"Wizard", [](FAppearance& Look)
			{
				Style(Look, FColor(240, 192, 162), "Sweep", FColor(94, 58, 36), "Full");
				Look.BeardColour = FColor(124, 74, 45);
				Face(Look, "Default", "Bright", BrownEyes, "Straight", "Button", "Smile");
				Dress(Look, 10, {FColor(112, 184, 236), White, Black, Black, White, Gold});
				Look.Pattern = "Stripes";
				Look.ShirtSecond = White;
				Look.Height = -0.6f;
				Look.bArmband = true;
				Look.ArmbandColour = FColor(30, 80, 190);
			}},
			{"Showman", [](FAppearance& Look)
			{
				// Hair fades downwards, so the tips are the clipped sides.
				Style(Look, FColor(204, 146, 102), "FauxHawk", FColor(250, 216, 122), "Goatee");
				Look.HairTips = Look.BeardColour = Look.Brows.Colour = FColor(62, 40, 26);
				Look.bHairFades = true;
				Look.FadeAt = 0.55f;
				Face(Look, "Sharp", "Bright", BrownEyes, "Arched", "Button", "Tongue");
				Dress(Look, 10, {FColor(255, 214, 10), FColor(0, 142, 72), FColor(0, 122, 62), FColor(24, 66, 180), White, FColor(250, 80, 150)});
				Look.Build = -0.3f;
			}},
			{"Flash", [](FAppearance& Look)
			{
				Style(Look, FColor(116, 74, 49), "Buzz", FColor(25, 19, 17));
				Face(Look, "Sharp", "Bright", BrownEyes, "Straight", "Wide", "Grin");
				Dress(Look, 10, {FColor(24, 38, 104), FColor(214, 32, 44), White, White, FColor(214, 32, 44), FColor(255, 120, 30)});
				Look.Height = 0.2f;
			}},
			{"Viking", [](FAppearance& Look)
			{
				Style(Look, FColor(252, 214, 190), "TiedBack", FColor(246, 208, 124));
				Look.Brows.Colour = FColor(206, 160, 84);
				Face(Look, "Square", "Angry", FColor(84, 146, 214), "Straight", "Button", "Flat");
				Look.Cheeks.Style = "Blush";
				Look.Cheeks.Colour = FColor(246, 178, 158);
				Dress(Look, 9, {FColor(118, 188, 236), White, FColor(24, 38, 84), White, FColor(118, 188, 236), FColor(190, 250, 60), Black});
				Look.Height = 1.f;
				Look.Build = 0.8f;
			}},
			{"Pharaoh", [](FAppearance& Look)
			{
				Style(Look, FColor(208, 154, 112), "BigCurls", FColor(27, 21, 19), "Full");
				Face(Look, "Default", "Bright", BrownEyes, "Bushy", "Button", "Smile");
				Dress(Look, 11, {FColor(200, 16, 40), White, White, FColor(200, 16, 40), FColor(200, 16, 40), White, FColor(40, 200, 190)});
				Look.Height = -0.1f;
			}},
			{"Juggler", [](FAppearance& Look)
			{
				Style(Look, FColor(154, 100, 65), "CurlyTail", FColor(31, 23, 21), "Goatee");
				Face(Look, "Sharp", "Happy", BrownEyes, "Arched", "Wide", "Laugh");
				Looks::PutOn(Look.HeadItems[0], EWardrobe::HeadItem, "Headband");
				Dress(Look, 10, {FColor(18, 58, 160), Gold, Gold, FColor(18, 58, 160), FColor(18, 58, 160), White, Gold});
				Look.Pattern = "Stripes";
				Look.ShirtSecond = FColor(156, 14, 54);
				Look.Height = 0.2f;
			}},
			{"Maestro", [](FAppearance& Look)
			{
				Style(Look, FColor(234, 186, 150), "Balding", FColor(60, 43, 35));
				Face(Look, "Sharp", "Narrow", FColor(96, 128, 92), "Straight", "Pointy", "Flat");
				Dress(Look, 5, {White, FColor(92, 84, 170), Black, White, White, Black, Gold});
				Look.Shirt = "Long";
				Look.Height = 0.6f;
				Look.Build = 0.3f;
			}}};
		return All;
	}
}

FAppearance Lookalikes::LookOf(FName Id)
{
	FAppearance Look = Looks::Default(EFootballTeam::Home);
	if (const FMake* Make = Makers().Find(Id))
	{
		(*Make)(Look);
		Look.Tidy();
	}
	return Look;
}

FName Lookalikes::Behind(const FAppearance& Look)
{
	static const TMap<FName, FAppearance> People = []()
	{
		TMap<FName, FAppearance> Made;
		for (const FWardrobeItem& Person : Wardrobe::Items(EWardrobe::Lookalike))
		{
			Made.Add(Person.Id, LookOf(Person.Id));
		}
		return Made;
	}();
	for (const TPair<FName, FAppearance>& Person : People)
	{
		const FAppearance& Theirs = Person.Value;
		if (Look.Skin == Theirs.Skin && Look.Hair == Theirs.Hair && Look.HairColour == Theirs.HairColour && Look.Beard == Theirs.Beard)
		{
			return Person.Key;
		}
	}
	return NAME_None;
}
