#pragma once

#include "CoreMinimal.h"
#include "Locker/Wardrobe.h"
#include "Wallet.generated.h"

struct FAppearance;

/** One thing out of the wardrobe. */
struct FWardrobePick
{
	EWardrobe Kind = EWardrobe::Jaw;
	FName Id;

	bool operator==(const FWardrobePick& Other) const = default;
};

/** The coins somebody has, and what they have bought with them. Kept on this device, inside ULockerSave. */
USTRUCT()
struct FOOTBALLGAME_API FWallet
{
	GENERATED_BODY()

	int32 GetCoins() const { return Earned + Bought; }
	void Earn(int32 Coins) { Earned += Coins; }

	/** Whether they can wear something. Everybody has what is free, and can always go without. */
	bool Owns(EWardrobe Kind, FName Id) const;

	/** What a look has on that is not theirs yet, each thing once. A lookalike stands for everything it comes with. */
	TArray<FWardrobePick> Missing(const FAppearance& Look) const;

	/** Nothing for what is already theirs. */
	int32 PriceOf(EWardrobe Kind, FName Id) const;
	int32 PriceOf(TConstArrayView<FWardrobePick> Picks) const;

	/** All of them, or none if they cannot pay for the lot. A lookalike brings everything it wears. */
	bool Buy(TConstArrayView<FWardrobePick> Picks);

	/** Swaps whatever is not theirs for what the default look has there, and a lookalike that is not theirs for the whole default look. */
	void TakeBack(FAppearance& Look) const;

	/** Whether a win now would be their first of the day, by this device's clock. Turning the clock back does not bring the day round again. */
	bool IsFirstWinOn(const FDateTime& Now) const { return Now.GetDate() > LastWin; }
	void NoteWin(const FDateTime& Now) { LastWin = FMath::Max(LastWin, Now.GetDate()); }

private:
	/** Coins from playing. Spent before any bought ones. */
	UPROPERTY() int32 Earned = 0;

	/** Coins paid for with money. Nothing sells them yet. They are kept apart because they will need looking after somewhere safer than this. */
	UPROPERTY() int32 Bought = 0;

	/** By Wardrobe::Key. */
	UPROPERTY() TSet<FName> Owned;

	/** The day they last won. */
	UPROPERTY() FDateTime LastWin = FDateTime(0);
};
