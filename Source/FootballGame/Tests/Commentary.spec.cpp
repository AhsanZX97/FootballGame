#include "Match/Commentary.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCommentarySpec, "JustFootball.Commentary",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	static FString Quip(const FCall& Call) { return Call.Quip.ToString(); }
	static FString Headline(const FCall& Call) { return Call.Headline.ToString(); }

	/** Everything it can say about one moment. */
	static TSet<FString> Everything(TFunctionRef<FCall(uint32)> Say)
	{
		TSet<FString> Said;
		for (uint32 Pick = 0; Pick < 50; ++Pick)
		{
			Said.Add(Quip(Say(Pick)));
		}
		return Said;
	}
END_DEFINE_SPEC(FCommentarySpec)

void FCommentarySpec::Define()
{
	Describe("before a kickoff", [this]()
	{
		It("only asks if they are ready before the first", [this]()
		{
			const FCall Call = Commentary::ForKickoff({0, 0, 2});
			TestEqual("headline", Headline(Call), FString("READY?"));
			TestTrue("nothing to add", Call.Quip.IsEmpty());
		});

		It("says so when the next goal wins it for either of them", [this]()
		{
			TestEqual("one all, first to two", Headline(Commentary::ForKickoff({1, 1, 2})), FString("NEXT GOAL WINS!"));
			TestEqual("first to one", Headline(Commentary::ForKickoff({0, 0, 1})), FString("NEXT GOAL WINS!"));
		});

		It("knows whose match point it is", [this]()
		{
			const FCall Mine = Commentary::ForKickoff({1, 0, 2});
			const FCall Theirs = Commentary::ForKickoff({0, 1, 2});
			TestEqual("mine", Headline(Mine), FString("MATCH POINT!"));
			TestEqual("theirs", Headline(Theirs), FString("MATCH POINT!"));
			TestNotEqual("said differently", Quip(Mine), Quip(Theirs));
		});

		It("has something to say about any other score", [this]()
		{
			TSet<FString> Said;
			for (const FStanding& Standing : {FStanding{1, 1, 3}, FStanding{1, 0, 3}, FStanding{0, 1, 3}})
			{
				const FCall Call = Commentary::ForKickoff(Standing);
				TestEqual("headline", Headline(Call), FString("READY?"));
				TestFalse("a quip", Call.Quip.IsEmpty());
				Said.Add(Quip(Call));
			}
			TestEqual("level, ahead and behind are not the same", Said.Num(), 3);
		});
	});

	Describe("after a goal", [this]()
	{
		It("calls a goal with enough tricks behind it a golazo", [this]()
		{
			TestEqual("plain", Headline(Commentary::ForGoal({1, 0, 2}, true, Commentary::GolazoTricks - 1, 0)), FString("GOAL!"));
			TestEqual("fancy", Headline(Commentary::ForGoal({1, 0, 2}, true, Commentary::GolazoTricks, 0)), FString("GOLAZO!"));
		});

		It("does not cheer for the other side", [this]()
		{
			const TSet<FString> Ours = Everything([](uint32 Pick) { return Commentary::ForGoal({1, 0, 2}, true, 0, Pick); });
			const TSet<FString> Theirs = Everything([](uint32 Pick) { return Commentary::ForGoal({0, 1, 2}, false, 0, Pick); });
			TestTrue("nothing in common", Ours.Intersect(Theirs).IsEmpty());
		});

		It("does not always say the same thing", [this]()
		{
			TestTrue("mine", Everything([](uint32 Pick) { return Commentary::ForGoal({1, 0, 2}, true, 0, Pick); }).Num() > 3);
			TestTrue("theirs", Everything([](uint32 Pick) { return Commentary::ForGoal({0, 1, 2}, false, 0, Pick); }).Num() > 3);
		});

		It("copes with any pick", [this]()
		{
			TestFalse("the biggest", Commentary::ForGoal({1, 0, 2}, true, 0, MAX_uint32).Quip.IsEmpty());
		});

		It("says when that was the winner", [this]()
		{
			const TSet<FString> Said = Everything([](uint32 Pick) { return Commentary::ForGoal({2, 1, 2}, true, 0, Pick); });
			TestTrue("one thing to say", Said.Num() == 1);
			TestTrue("nothing like the others", Said.Intersect(Everything([](uint32 Pick) { return Commentary::ForGoal({1, 1, 2}, true, 0, Pick); })).IsEmpty());
		});
	});

	It("sends them from the tutorial to a real match", [this]()
	{
		TestFalse("something to start with", Commentary::ForTutorial().Headline.IsEmpty());
		TestTrue("somebody to play", Quip(Commentary::ForTutorialOver()).Contains(TEXT("rival")));
	});

	Describe("at full time", [this]()
	{
		It("tells the winner from the loser", [this]()
		{
			TestEqual("won", Headline(Commentary::ForResult({2, 1, 2}, 0)), FString("YOU WIN!"));
			TestEqual("lost", Headline(Commentary::ForResult({1, 2, 2}, 0)), FString("YOU LOSE!"));
		});

		It("notices a thrashing and a close one", [this]()
		{
			const TSet<FString> Thrashing = Everything([](uint32 Pick) { return Commentary::ForResult({3, 0, 3}, Pick); });
			const TSet<FString> Close = Everything([](uint32 Pick) { return Commentary::ForResult({3, 2, 3}, Pick); });
			const TSet<FString> Thrashed = Everything([](uint32 Pick) { return Commentary::ForResult({0, 3, 3}, Pick); });
			const TSet<FString> Unlucky = Everything([](uint32 Pick) { return Commentary::ForResult({2, 3, 3}, Pick); });
			TestTrue("winning", Thrashing.Intersect(Close).IsEmpty());
			TestTrue("losing", Thrashed.Intersect(Unlucky).IsEmpty());
			TestTrue("either way", Thrashing.Intersect(Thrashed).IsEmpty());
		});

		It("does not call one goal a thrashing when it only takes one", [this]()
		{
			const TSet<FString> Said = Everything([](uint32 Pick) { return Commentary::ForResult({1, 0, 1}, Pick); });
			TestTrue("that is a close one", Said.Intersect(Everything([](uint32 Pick) { return Commentary::ForResult({3, 0, 3}, Pick); })).IsEmpty());
		});
	});
}

#endif
