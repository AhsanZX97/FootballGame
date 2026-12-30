#include "Locker/Wallet.h"
#include "Core/JustFootballSettings.h"
#include "Locker/Appearance.h"
#include "Locker/Lookalikes.h"

namespace
{
	/** Everything a look has on, each thing once. */
	TArray<FWardrobePick> PartsOf(FAppearance Look)
	{
		TArray<FWardrobePick> Parts;
		Look.ForEachStyle([&Parts](EWardrobe Kind, FName& Style) { Parts.AddUnique({Kind, Style}); });
		for (const FWardrobeItem& Extra : Wardrobe::Items(EWardrobe::Extra))
		{
			if (Look.GetExtra(Extra.Id))
			{
				Parts.Add({EWardrobe::Extra, Extra.Id});
			}
		}
		return Parts;
	}
}

bool FWallet::Owns(EWardrobe Kind, FName Id) const
{
	const FWardrobeItem* Known = Wardrobe::Find(Kind, Id);
	return !Known || Known->Price == EPrice::Free || Owned.Contains(Known->Key);
}

TArray<FWardrobePick> FWallet::Missing(const FAppearance& Look) const
{
	TArray<FWardrobePick> Found;
	TArray<FWardrobePick> Included;
	if (const FName Person = Lookalikes::Behind(Look); !Owns(EWardrobe::Lookalike, Person))
	{
		Found.Add({EWardrobe::Lookalike, Person});
		Included = PartsOf(Lookalikes::LookOf(Person));
	}
	for (const FWardrobePick& Part : PartsOf(Look))
	{
		if (!Owns(Part.Kind, Part.Id) && !Included.Contains(Part))
		{
			Found.Add(Part);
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
	case EPrice::Star: return Money.Star;
	case EPrice::Legend: return Money.Legend;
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
		if (Pick.Kind == EWardrobe::Lookalike)
		{
			for (const FWardrobePick& Part : PartsOf(Lookalikes::LookOf(Pick.Id)))
			{
				if (!Owns(Part.Kind, Part.Id))
				{
					Owned.Add(Wardrobe::Key(Part.Kind, Part.Id));
				}
			}
		}
	}
	return true;
}

void FWallet::TakeBack(FAppearance& Look) const
{
	TMap<EWardrobe, FName> Usual;
	FAppearance Basic = Looks::Default(EFootballTeam::Home);
	Basic.ForEachStyle([&Usual](EWardrobe Kind, FName& Style) { Usual.Add(Kind, Style); });

	if (!Owns(EWardrobe::Lookalike, Lookalikes::Behind(Look)))
	{
		Look = Basic;
	}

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
