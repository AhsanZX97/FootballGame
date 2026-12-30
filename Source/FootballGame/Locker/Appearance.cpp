#include "Locker/Appearance.h"
#include "Core/FootballLook.h"
#include "Locker/Wallet.h"
#include "Locker/Wardrobe.h"
#include "Misc/Base64.h"
#include "Misc/Compression.h"
#include "Misc/StringOutputDevice.h"

namespace
{
	FColor Rgb(const FLinearColor& Colour)
	{
		return Colour.ToFColorSRGB();
	}

	void Limit(float& Value, float Lowest = -1.f, float Highest = 1.f)
	{
		Value = FMath::IsFinite(Value) ? FMath::Clamp(Value, Lowest, Highest) : (Lowest + Highest) * 0.5f;
	}

	/** Without this a look could be see-through, and two that match would not count as the same. */
	void MakeSolid(FColor& Colour)
	{
		Colour.A = 255;
	}

	void TidyStyle(FName& Style, EWardrobe Kind)
	{
		if (!Wardrobe::Find(Kind, Style))
		{
			Style = Wardrobe::IsOptional(Kind) ? NAME_None : Wardrobe::Items(Kind)[0].Id;
		}
	}

	void TidyFace(FFacePart& Part)
	{
		MakeSolid(Part.Colour);
		MakeSolid(Part.Second);
		for (float* Value : {&Part.Fit.Width, &Part.Fit.Height, &Part.Fit.Up, &Part.Fit.Across, &Part.Fit.Spacing, &Part.Fit.Tilt})
		{
			Limit(*Value);
		}
	}

	void TidyItems(TArrayView<FWornItem> Items)
	{
		for (FWornItem& Worn : Items)
		{
			MakeSolid(Worn.First);
			MakeSolid(Worn.Second);
			for (float* Value : {&Worn.Fit.Across, &Worn.Fit.Up, &Worn.Fit.Out, &Worn.Fit.Tilt, &Worn.Fit.Turn, &Worn.Fit.Roll, &Worn.Fit.Size, &Worn.Fit.Width, &Worn.Fit.Height, &Worn.Fit.Depth})
			{
				Limit(*Value);
			}
		}
	}

	void TidySides(ESides& Sides)
	{
		Sides = Sides > ESides::Right ? ESides::Both : Sides;
	}

	/** Roughly how different two colours look, from 0 for the same to about 3 for black and white. */
	double Difference(const FColor& A, const FColor& B)
	{
		const double MeanRed = (A.R + B.R) / 510.0;
		const FVector Gap(FVector(A.R - B.R, A.G - B.G, A.B - B.B) / 255.0);
		return FMath::Sqrt((2.0 + MeanRed) * Gap.X * Gap.X + 4.0 * Gap.Y * Gap.Y + (3.0 - MeanRed) * Gap.Z * Gap.Z);
	}
}

bool FAppearance::operator==(const FAppearance& Other) const
{
	return StaticStruct()->CompareScriptStruct(this, &Other, PPF_None);
}

void FAppearance::Tidy()
{
	for (FColor* Colour : {&Skin, &HairColour, &HairTips, &BeardColour, &NumberColour, &ShirtColour, &ShirtSecond, &ShirtTrim, &ShortsColour, &ShortsStripe, &SockLeft, &SockRight, &SockTrim,
		&BootLeft, &BootRight, &BootTrim, &Soles, &KneeColour, &GloveColour, &GloveTrim, &ArmbandColour})
	{
		MakeSolid(*Colour);
	}
	Limit(Height);
	Limit(Build);
	Limit(FadeAt, 0.f, 1.f);
	Limit(FadeSoftness, 0.f, 1.f);
	Number = FMath::Clamp(Number, 0, HighestNumber);
	TidySides(SocksOn);
	TidySides(KneesOn);

	ForEachStyle([](EWardrobe Kind, FName& Style) { TidyStyle(Style, Kind); });
	for (FFacePart* Part : {&Eyes, &Brows, &Nose, &Mouth, &Cheeks})
	{
		TidyFace(*Part);
	}
	TidyItems(HeadItems);
	TidyItems(FaceItems);
	TidyItems(BodyItems);
}

void FAppearance::ForEachStyle(TFunctionRef<void(EWardrobe, FName&)> Visit)
{
	const auto VisitItems = [&Visit](EWardrobe Kind, TArrayView<FWornItem> Items)
	{
		for (FWornItem& Worn : Items)
		{
			Visit(Kind, Worn.Item);
		}
	};
	Visit(EWardrobe::Jaw, Jaw);
	Visit(EWardrobe::Ears, Ears);
	Visit(EWardrobe::Eyes, Eyes.Style);
	Visit(EWardrobe::Brows, Brows.Style);
	Visit(EWardrobe::Nose, Nose.Style);
	Visit(EWardrobe::Mouth, Mouth.Style);
	Visit(EWardrobe::Cheeks, Cheeks.Style);
	Visit(EWardrobe::Hair, Hair);
	Visit(EWardrobe::Beard, Beard);
	VisitItems(EWardrobe::HeadItem, HeadItems);
	VisitItems(EWardrobe::FaceItem, FaceItems);
	VisitItems(EWardrobe::BodyItem, BodyItems);
	Visit(EWardrobe::Pattern, Pattern);
	Visit(EWardrobe::Shirt, Shirt);
	Visit(EWardrobe::Shorts, Shorts);
	Visit(EWardrobe::Socks, Socks);
	Visit(EWardrobe::Boots, Boots);
	Visit(EWardrobe::Knees, Knees);
}

bool& FAppearance::GetExtra(FName Id)
{
	check(Wardrobe::Find(EWardrobe::Extra, Id));
	return Id == "Gloves" ? bGloves : bArmband;
}

FAppearance Looks::Default(EFootballTeam Team)
{
	const bool bHome = Team == EFootballTeam::Home;
	const FLinearColor White(0.95f, 0.95f, 0.97f);
	const FLinearColor Dark(0.05f, 0.05f, 0.07f);
	const FLinearColor Shirt = FootballLook::TeamColour(Team);

	FAppearance Look;
	Look.Skin = Rgb(bHome ? FLinearColor(0.88f, 0.46f, 0.33f) : FLinearColor(0.36f, 0.17f, 0.09f));
	Look.Ears = "Round";
	Look.Eyes.Style = "Bright";
	Look.Eyes.Colour = Rgb(FLinearColor(0.012f, 0.010f, 0.015f));
	Look.Eyes.Second = FColor(74, 128, 210);
	Look.Nose.Style = "Button";
	Look.Mouth.Style = "Smile";
	Look.Mouth.Colour = Rgb(FLinearColor(0.16f, 0.02f, 0.02f));
	Look.Mouth.Second = FColor(238, 110, 110);
	Look.Cheeks.Colour = FColor(238, 110, 100);

	Look.Hair = bHome ? FName("Mop") : FName("Curls");
	Look.HairColour = Rgb(bHome ? FLinearColor(0.10f, 0.045f, 0.02f) : FLinearColor(0.95f, 0.70f, 0.22f));
	Look.HairTips = FColor(255, 200, 90);
	Look.BeardColour = Look.HairColour;
	Look.Brows.Style = "Arched";
	Look.Brows.Colour = Look.HairColour;
	if (!bHome)
	{
		PutOn(Look.HeadItems[0], EWardrobe::HeadItem, "Headband");
	}

	Look.Number = bHome ? 10 : 9;
	Look.NumberColour = Rgb(White);
	Look.Pattern = "Stripes";
	Look.ShirtColour = Rgb(Shirt);
	Look.ShirtSecond = Rgb(Shirt * 0.62f);
	Look.ShirtTrim = Rgb(White);
	Look.ShortsColour = Rgb(bHome ? White : Dark);
	Look.ShortsStripe = Rgb(Shirt);
	Look.Socks = "Long";
	Look.SockLeft = Look.SockRight = Rgb(Shirt);
	Look.SockTrim = Rgb(Shirt);
	Look.BootLeft = Look.BootRight = Rgb(bHome ? FLinearColor(1.0f, 0.75f, 0.05f) : FLinearColor(0.05f, 0.90f, 0.75f));
	Look.BootTrim = Rgb(White);
	Look.Soles = Rgb(bHome ? Dark : White);
	Look.KneeColour = Rgb(Dark);
	Look.GloveColour = Rgb(Dark);
	Look.GloveTrim = Rgb(White);
	Look.ArmbandColour = Rgb(FootballLook::GoldColour);
	Look.Tidy();
	return Look;
}

void Looks::PutOn(FWornItem& Slot, EWardrobe Kind, FName Item)
{
	Slot = FWornItem();
	if (const FWardrobeItem* Known = Wardrobe::Find(Kind, Item))
	{
		Slot.Item = Item;
		Slot.First = Known->Colours[0];
		Slot.Second = Known->Colours.Last();
	}
}

FAppearance Looks::RivalOf(const FAppearance& Player)
{
	return InAwayKit(Default(EFootballTeam::Away), Player);
}

FAppearance Looks::InAwayKit(const FAppearance& Look, const FAppearance& Other)
{
	/** Different enough to tell apart from the far end of the pitch. */
	constexpr double Distinct = 1.0;

	struct FKit
	{
		FColor Shirt;
		FColor Shorts;
	};
	FAppearance Rival = Look;
	const FKit Kits[] = {{Rival.ShirtColour, Rival.ShortsColour}, {FColor(245, 245, 248), FColor(40, 40, 48)}, {FColor(255, 205, 40), FColor(30, 90, 60)}, {FColor(40, 40, 48), FColor(245, 245, 248)}};

	const FKit* Best = &Kits[0];
	double Furthest = 0.0;
	for (const FKit& Kit : Kits)
	{
		const double Gap = Difference(Kit.Shirt, Other.ShirtColour);
		if (Gap >= Distinct)
		{
			Best = &Kit;
			break;
		}
		if (Gap > Furthest)
		{
			Furthest = Gap;
			Best = &Kit;
		}
	}
	if (Best != &Kits[0])
	{
		const bool bPale = Difference(Best->Shirt, FColor::White) < Distinct;
		Rival.ShirtColour = Best->Shirt;
		Rival.ShirtSecond = Rgb(FLinearColor(Best->Shirt) * 0.72f).WithAlpha(255);
		Rival.ShirtTrim = Rival.NumberColour = bPale ? FColor(40, 40, 48) : FColor(245, 245, 248);
		Rival.ShortsColour = Best->Shorts;
		Rival.SockLeft = Rival.SockRight = Rival.SockTrim = Best->Shirt;
	}
	return Rival;
}

FAppearance Looks::InTeamKit(const FAppearance& Look, EFootballTeam Team)
{
	constexpr float Shade = 0.62f;
	const FColor White(245, 245, 248);
	const FColor Dark(40, 40, 48);

	/** Deeper than the colours on the screen's signs, which the sun would turn pale blue and orange. */
	const FLinearColor Shirt = Team == EFootballTeam::Home ? FLinearColor(0.015f, 0.15f, 0.82f) : FLinearColor(0.70f, 0.010f, 0.018f);

	FAppearance Dressed = Look;
	Dressed.ShirtColour = Dressed.ShortsStripe = Dressed.SockLeft = Dressed.SockRight = Rgb(Shirt);
	Dressed.ShirtSecond = Rgb(Shirt * Shade);
	Dressed.ShirtTrim = Dressed.NumberColour = Dressed.SockTrim = White;
	Dressed.ShortsColour = Team == EFootballTeam::Home ? White : Dark;
	return Dressed;
}

FAppearance Looks::OfComputer(int32 Seat)
{
	struct FPerson
	{
		int32 Seed;
		const TCHAR* Hair;
	};

	/** Picked by eye. Each makes a different person. Their hair is named so that they do not change when there are more hairstyles. */
	constexpr FPerson People[] = {{21, TEXT("Mohawk")}, {4, TEXT("Dreads")}, {33, TEXT("Bowl")}, {12, TEXT("SidePart")}};

	const EFootballTeam Team = Football::TeamOf(Seat);
	if (Seat < 2)
	{
		return InTeamKit(Default(Team), Team);
	}
	const FPerson& Person = People[Seat % UE_ARRAY_COUNT(People)];
	FRandomStream Dice(Person.Seed);
	FAppearance Look = Random(Dice);
	Look.Hair = Person.Hair;
	Look.Number = Team == EFootballTeam::Home ? 7 : 11;
	return InTeamKit(Look, Team);
}

FAppearance Looks::Random(FRandomStream& Dice, const FWallet* Wallet)
{
	static const FColor Skins[] = {FColor(255, 224, 196), FColor(242, 196, 158), FColor(224, 172, 128), FColor(198, 140, 96), FColor(158, 104, 66), FColor(118, 74, 46), FColor(82, 52, 36)};
	static const FColor Hairs[] = {FColor(34, 26, 24), FColor(88, 56, 34), FColor(150, 92, 44), FColor(250, 214, 120), FColor(206, 78, 36), FColor(150, 156, 170), FColor(240, 110, 170), FColor(70, 140, 235), FColor(70, 190, 130)};
	static const FColor Irises[] = {FColor(74, 128, 210), FColor(74, 150, 90), FColor(130, 82, 46), FColor(150, 90, 200)};

	const auto Any = [&Dice](TConstArrayView<FColor> Colours) { return Colours[Dice.RandHelper(Colours.Num())]; };
	const auto Style = [&Dice, Wallet](EWardrobe Kind)
	{
		TArray<FName> Choices;
		for (const FWardrobeItem& Item : Wardrobe::Items(Kind))
		{
			if (!Wallet || Wallet->Owns(Kind, Item.Id))
			{
				Choices.Add(Item.Id);
			}
		}
		return Choices.IsEmpty() ? FName() : Choices[Dice.RandHelper(Choices.Num())];
	};
	const auto Chance = [&Dice](float Odds) { return Dice.FRand() < Odds; };
	const auto Vivid = [&Dice]() { return FLinearColor(Dice.FRandRange(0.f, 360.f), Dice.FRandRange(0.65f, 0.95f), Dice.FRandRange(0.35f, 1.f)).HSVToLinearRGB().ToFColorSRGB(); };
	const auto Neutral = [&Chance]() { return Chance(0.5f) ? FColor(245, 245, 248) : FColor(40, 40, 48); };

	FAppearance Look = Default(EFootballTeam::Home);
	Look.Skin = Any(Skins);
	Look.Jaw = Style(EWardrobe::Jaw);
	Look.Ears = Style(EWardrobe::Ears);
	Look.Height = Dice.FRandRange(-0.8f, 0.8f);
	Look.Build = Dice.FRandRange(-0.7f, 0.7f);

	Look.Eyes.Style = Style(EWardrobe::Eyes);
	Look.Eyes.Second = Any(Irises);
	Look.Mouth.Style = Style(EWardrobe::Mouth);
	Look.Nose.Style = Style(EWardrobe::Nose);
	Look.Brows.Style = Style(EWardrobe::Brows);
	Look.Cheeks.Style = Chance(0.35f) ? Style(EWardrobe::Cheeks) : NAME_None;

	Look.Hair = Chance(0.95f) ? Style(EWardrobe::Hair) : NAME_None;
	Look.HairColour = Look.Brows.Colour = Look.BeardColour = Any(Hairs);
	Look.HairTips = Any(Hairs);
	Look.bHairFades = Chance(0.25f);
	Look.bFlipHair = Chance(0.5f);
	Look.Beard = Chance(0.2f) ? Style(EWardrobe::Beard) : NAME_None;
	const auto MaybeWear = [&](FWornItem& Slot, EWardrobe Kind, float Odds)
	{
		if (Chance(Odds))
		{
			PutOn(Slot, Kind, Style(Kind));
		}
	};
	MaybeWear(Look.HeadItems[0], EWardrobe::HeadItem, 0.4f);
	MaybeWear(Look.FaceItems[0], EWardrobe::FaceItem, 0.25f);
	MaybeWear(Look.BodyItems[0], EWardrobe::BodyItem, 0.25f);

	const FColor Main = Vivid();
	const FColor Other = Chance(0.5f) ? Neutral() : Vivid();
	Look.Number = Dice.RandRange(1, FAppearance::HighestNumber);
	Look.Pattern = Style(EWardrobe::Pattern);
	Look.Shirt = Style(EWardrobe::Shirt);
	Look.ShirtColour = Main;
	Look.ShirtSecond = Other;
	Look.ShirtTrim = Other;
	Look.NumberColour = Difference(Main, FColor::White) > Difference(Main, FColor::Black) * 0.7 ? FColor(245, 245, 248) : FColor(28, 28, 34);
	Look.Shorts = Style(EWardrobe::Shorts);
	Look.ShortsColour = Chance(0.5f) ? Neutral() : Main;
	Look.bShortsStripe = Chance(0.4f);
	Look.ShortsStripe = Other;
	Look.Socks = Style(EWardrobe::Socks);
	Look.SockLeft = Look.SockRight = Main;
	Look.SockTrim = Other;
	Look.Boots = Style(EWardrobe::Boots);
	Look.BootLeft = Look.BootRight = Vivid();
	Look.Knees = Chance(0.2f) ? Style(EWardrobe::Knees) : NAME_None;
	for (const FWardrobeItem& Extra : Wardrobe::Items(EWardrobe::Extra))
	{
		Look.GetExtra(Extra.Id) = Chance(0.15f) && (!Wallet || Wallet->Owns(EWardrobe::Extra, Extra.Id));
	}
	Look.Tidy();
	return Look;
}

namespace
{
	const TCHAR* CodePrefix = TEXT("JF1:");

	/** More than any real look needs. A code claiming to unpack to more than this is not one of ours. */
	constexpr int32 LongestLook = 32 * 1024;

	/** Goes in front of the packed look, so that a damaged code is spotted before it is unpacked. */
	struct FCodeHeader
	{
		uint32 Checksum;
		uint32 Length;
	};
}

FString LookCode::Write(const FAppearance& Look)
{
	// Only what differs from a blank look is written, which keeps codes short.
	const FAppearance Blank;
	FString Text;
	FAppearance::StaticStruct()->ExportText(Text, &Look, &Blank, nullptr, PPF_None, nullptr);
	const FTCHARToUTF8 Plain(*Text);

	int32 PackedSize = FCompression::CompressMemoryBound(NAME_Zlib, Plain.Length());
	TArray<uint8> Code;
	Code.SetNumUninitialized(sizeof(FCodeHeader) + PackedSize);
	uint8* Packed = Code.GetData() + sizeof(FCodeHeader);
	verify(FCompression::CompressMemory(NAME_Zlib, Packed, PackedSize, Plain.Get(), Plain.Length()));
	const FCodeHeader Header{FCrc::MemCrc32(Packed, PackedSize), static_cast<uint32>(Plain.Length())};
	FMemory::Memcpy(Code.GetData(), &Header, sizeof(FCodeHeader));
	Code.SetNum(sizeof(FCodeHeader) + PackedSize);
	return CodePrefix + FBase64::Encode(Code, EBase64Mode::UrlSafe);
}

TOptional<FAppearance> LookCode::Read(const FString& Text)
{
	const FString Trimmed = Text.TrimStartAndEnd();
	TArray<uint8> Code;
	if (!Trimmed.StartsWith(CodePrefix, ESearchCase::CaseSensitive) || Trimmed.Len() > LongestLook
		|| !FBase64::Decode(Trimmed.RightChop(FCString::Strlen(CodePrefix)), Code, EBase64Mode::UrlSafe) || Code.Num() <= static_cast<int32>(sizeof(FCodeHeader)))
	{
		return {};
	}
	FCodeHeader Header;
	FMemory::Memcpy(&Header, Code.GetData(), sizeof(FCodeHeader));
	const uint8* Packed = Code.GetData() + sizeof(FCodeHeader);
	const int32 PackedSize = Code.Num() - sizeof(FCodeHeader);
	if (Header.Length == 0 || Header.Length > LongestLook || Header.Checksum != FCrc::MemCrc32(Packed, PackedSize))
	{
		return {};
	}
	TArray<uint8> Plain;
	Plain.SetNumUninitialized(Header.Length);
	if (!FCompression::UncompressMemory(NAME_Zlib, Plain.GetData(), Plain.Num(), Packed, PackedSize, COMPRESS_NoFlags))
	{
		return {};
	}

	const FUTF8ToTCHAR Converted(reinterpret_cast<const ANSICHAR*>(Plain.GetData()), Plain.Num());
	const FString Written(Converted.Length(), Converted.Get());
	FAppearance Look;
	FStringOutputDevice Complaints;
	const TCHAR* End = FAppearance::StaticStruct()->ImportText(*Written, &Look, nullptr, PPF_None, &Complaints, TEXT("Appearance"));
	if (!End || *End || !Complaints.IsEmpty())
	{
		return {};
	}
	Look.Tidy();
	return Look;
}
