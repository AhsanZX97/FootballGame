#include "Locker/Wallet.h"
#include "Core/JustFootballSettings.h"
#include "Locker/Appearance.h"

bool FWallet::Owns(EWardrobe Kind, FName Id) const
{
	const FWardrobeItem* Known = Wardrobe::Find(Kind, Id);
	return !Known || Known->Price == EPrice::Free || Owned.Contains(Known->Key);
}

TArray<FWardrobePick> FWallet::Missing(const FAppearance& Look) const
{
	TArray<FWardrobePick> Found;
	const auto Check = [this, &Found](EWardrobe Kind, FName Id)
	{
		if (!Owns(Kind, Id))
		{
			Found.AddUnique({Kind, Id});
		}
	};
	FAppearance Worn = Look;
	Worn.ForEachStyle([&Check](EWardrobe Kind, FName& Style) { Check(Kind, Style); });
	for (const FWardrobeItem& Extra : Wardrobe::Items(EWardrobe::Extra))
	{
		if (Worn.GetExtra(Extra.Id))
		{
			Check(EWardrobe::Extra, Extra.Id);
		}
	}
	return Found;
}

int32 FWallet::PriceOf(EWardrobe Kind, FName Id) const
{
	if (Owns(Kind, Id))
	{
		return 0;
	}
	const FMoneyTuning& Money = UJustFootballSettings::Get().Money;
	switch (Wardrobe::Find(Kind, Id)->Price)
	{
	case EPrice::Nice: return Money.Nice;
	case EPrice::Best: return Money.Best;
	default: return Money.Common;
	}
}

int32 FWallet::PriceOf(TConstArrayView<FWardrobePick> Picks) const
{
	int32 Total = 0;
	for (const FWardrobePick& Pick : Picks)
	{
		Total += PriceOf(Pick.Kind, Pick.Id);
	}
	return Total;
}

bool FWallet::Buy(TConstArrayView<FWardrobePick> Picks)
{
	const int32 Price = PriceOf(Picks);
	if (Price > GetCoins())
	{
		return false;
	}
	const int32 FromEarned = FMath::Min(Price, Earned);
	Earned -= FromEarned;
	Bought -= Price - FromEarned;
	for (const FWardrobePick& Pick : Picks)
	{
		Owned.Add(Wardrobe::Key(Pick.Kind, Pick.Id));
	}
	return true;
}

void FWallet::TakeBack(FAppearance& Look) const
{
	TMap<EWardrobe, FName> Usual;
	FAppearance Basic = Looks::Default(EFootballTeam::Home);
	Basic.ForEachStyle([&Usual](EWardrobe Kind, FName& Style) { Usual.Add(Kind, Style); });

	Look.ForEachStyle([this, &Usual](EWardrobe Kind, FName& Style)
	{
		if (!Owns(Kind, Style))
		{
			Style = Usual[Kind];
		}
	});
	for (const FWardrobeItem& Extra : Wardrobe::Items(EWardrobe::Extra))
	{
		bool& bOn = Look.GetExtra(Extra.Id);
		bOn = bOn && Owns(EWardrobe::Extra, Extra.Id);
	}
}
