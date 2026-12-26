#pragma once

#include "CoreMinimal.h"

struct FMoneyTuning;

enum class EMatchEnd : uint8
{
	Won,
	Lost,

	/** The rival walked out without being behind, so nobody won. */
	CutShort
};

/** How a match went for one of the players. */
struct FMatchReport
{
	EMatchEnd End = EMatchEnd::Lost;

	/** How many it takes to win. */
	int32 GoalsToWin = 2;
	int32 Goals = 0;

	/** Links in the style chains that their goals were scored with. */
	int32 Tricks = 0;
	bool bOnline = false;
	bool bFirstWinOfDay = false;
};

enum class EPayFor : uint8
{
	Win,
	Loss,
	Goals,
	Tricks,
	Online,
	FirstWinOfDay
};

/** One line of what a match paid. */
struct FPayLine
{
	EPayFor For = EPayFor::Win;
	int32 Coins = 0;

	/** How many goals or tricks it is for. */
	int32 Count = 1;
};

/** Works out the coins for a match. Leaving one early pays nothing, so that is never asked about. */
namespace MatchPay
{
	/** In the order to show them, leaving out any that come to nothing. */
	FOOTBALLGAME_API TArray<FPayLine> WorkOut(const FMatchReport& Report, const FMoneyTuning& Tuning);
	FOOTBALLGAME_API int32 Total(TConstArrayView<FPayLine> Lines);
}
