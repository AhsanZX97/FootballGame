#include "Core/JustFootballSettings.h"
#include "Match/MatchPay.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FMatchPaySpec, "JustFootball.MatchPay",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FMoneyTuning Tuning;

	static FMatchReport Report(EMatchEnd End, int32 Goals)
	{
		FMatchReport Made;
		Made.End = End;
		Made.Goals = Goals;
		return Made;
	}

	int32 Pay(const FMatchReport& For) const { return MatchPay::Total(MatchPay::WorkOut(For, Tuning)); }

	int32 CoinsFor(const FMatchReport& Match, EPayFor For) const
	{
		const TArray<FPayLine> Lines = MatchPay::WorkOut(Match, Tuning);
		const FPayLine* Line = Lines.FindByPredicate([For](const FPayLine& Each) { return Each.For == For; });
		return Line ? Line->Coins : 0;
	}
END_DEFINE_SPEC(FMatchPaySpec)

void FMatchPaySpec::Define()
{
	BeforeEach([this]()
	{
		Tuning.Win = 30;
		Tuning.Loss = 10;
		Tuning.Goal = 10;
		Tuning.Trick = 5;
		Tuning.OnlineBonus = 0.5f;
		Tuning.FirstWinOfDay = 100;
	});

	It("pays more for winning than for losing", [this]()
	{
		TestEqual("won 2-1", Pay(Report(EMatchEnd::Won, 2)), 80);
		TestEqual("lost 1-2", Pay(Report(EMatchEnd::Lost, 1)), 30);
		TestEqual("lost 0-2", Pay(Report(EMatchEnd::Lost, 0)), 20);
	});

	It("pays more for a longer match", [this]()
	{
		FMatchReport Long = Report(EMatchEnd::Won, 3);
		Long.GoalsToWin = 3;
		TestEqual("best of 5", CoinsFor(Long, EPayFor::Win), 90);
	});

	It("pays for the tricks behind goals", [this]()
	{
		FMatchReport Match = Report(EMatchEnd::Lost, 1);
		Match.Tricks = 4;
		TestEqual("tricks", CoinsFor(Match, EPayFor::Tricks), 20);
	});

	It("pays half as much again online, but not on the bonus for the day", [this]()
	{
		FMatchReport Match = Report(EMatchEnd::Won, 2);
		Match.bOnline = true;
		Match.bFirstWinOfDay = true;
		TestEqual("online", CoinsFor(Match, EPayFor::Online), 40);
		TestEqual("in all", Pay(Match), 220);
	});

	It("only gives the first win of the day to a win", [this]()
	{
		FMatchReport Match = Report(EMatchEnd::Lost, 1);
		Match.bFirstWinOfDay = true;
		TestEqual("lost", CoinsFor(Match, EPayFor::FirstWinOfDay), 0);
		Match.End = EMatchEnd::Won;
		TestEqual("won", CoinsFor(Match, EPayFor::FirstWinOfDay), 100);
	});

	It("pays for the goals so far when the rival walks out, and nothing if there were none", [this]()
	{
		TestEqual("1-1", Pay(Report(EMatchEnd::CutShort, 1)), 10);
		TestTrue("0-0", MatchPay::WorkOut(Report(EMatchEnd::CutShort, 0), Tuning).IsEmpty());
	});

	It("leaves out lines that come to nothing", [this]()
	{
		for (const FPayLine& Line : MatchPay::WorkOut(Report(EMatchEnd::Lost, 0), Tuning))
		{
			TestTrue("worth showing", Line.Coins > 0);
		}
		TestEqual("only the match", MatchPay::WorkOut(Report(EMatchEnd::Lost, 0), Tuning).Num(), 1);
	});

	It("makes the cheapest things about two wins away, and the best a real wait", [this]()
	{
		const FMoneyTuning Usual;
		FMatchReport Win = Report(EMatchEnd::Won, 2);
		Win.Tricks = 2;
		const double Each = MatchPay::Total(MatchPay::WorkOut(Win, Usual));
		AddInfo(FString::Printf(TEXT("a win pays %.0f: %.1f, %.1f and %.1f wins"), Each, Usual.Common / Each, Usual.Nice / Each, Usual.Best / Each));
		TestTrue("common", Usual.Common / Each > 1.5 && Usual.Common / Each < 3.0);
		TestTrue("best", Usual.Best / Each > 20.0 && Usual.Best / Each < 35.0);
	});
}

#endif
