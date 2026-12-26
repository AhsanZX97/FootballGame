#include "Match/MatchPay.h"
#include "Core/JustFootballSettings.h"

TArray<FPayLine> MatchPay::WorkOut(const FMatchReport& Report, const FMoneyTuning& Tuning)
{
	TArray<FPayLine> Lines;
	const auto Add = [&Lines](EPayFor For, int32 Coins, int32 Count = 1)
	{
		if (Coins > 0)
		{
			Lines.Add({For, Coins, Count});
		}
	};
	if (Report.End == EMatchEnd::Won)
	{
		Add(EPayFor::Win, Tuning.Win * Report.GoalsToWin);
	}
	else if (Report.End == EMatchEnd::Lost)
	{
		Add(EPayFor::Loss, Tuning.Loss * Report.GoalsToWin);
	}
	Add(EPayFor::Goals, Tuning.Goal * Report.Goals, Report.Goals);
	Add(EPayFor::Tricks, Tuning.Trick * Report.Tricks, Report.Tricks);
	if (Report.bOnline)
	{
		Add(EPayFor::Online, FMath::RoundToInt32(Total(Lines) * Tuning.OnlineBonus));
	}
	if (Report.End == EMatchEnd::Won && Report.bFirstWinOfDay)
	{
		Add(EPayFor::FirstWinOfDay, Tuning.FirstWinOfDay);
	}
	return Lines;
}

int32 MatchPay::Total(TConstArrayView<FPayLine> Lines)
{
	int32 Coins = 0;
	for (const FPayLine& Line : Lines)
	{
		Coins += Line.Coins;
	}
	return Coins;
}
