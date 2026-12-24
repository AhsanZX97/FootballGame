#include "Match/MatchRules.h"
#include "Match/StyleChain.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FStyleChainSpec, "JustFootball.StyleChain",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FMatchTuning Tuning;
END_DEFINE_SPEC(FStyleChainSpec)

void FStyleChainSpec::Define()
{
	It("counts different moves but not repeats", [this]()
	{
		FStyleChain Chain;
		Chain.AddTouch(EFootballTeam::Home, {EStyleMove::Flick});
		Chain.AddTouch(EFootballTeam::Home, {EStyleMove::Flick});
		TestEqual("one flick", Chain.Value(), 1);
		Chain.AddTouch(EFootballTeam::Home, {EStyleMove::Volley});
		TestEqual("flick and volley", Chain.Value(), 2);
	});

	It("counts a bicycle kick double", [this]()
	{
		FStyleChain Chain;
		Chain.AddTouch(EFootballTeam::Home, {EStyleMove::BicycleKick});
		TestEqual("two", Chain.Value(), 2);
	});

	It("survives plain touches by the same team", [this]()
	{
		FStyleChain Chain;
		Chain.AddTouch(EFootballTeam::Home, {EStyleMove::Flick});
		Chain.AddTouch(EFootballTeam::Home, {});
		TestEqual("still one", Chain.Value(), 1);
	});

	It("starts again when the other team wins the ball", [this]()
	{
		FStyleChain Chain;
		Chain.AddTouch(EFootballTeam::Home, {EStyleMove::Flick});
		Chain.AddTouch(EFootballTeam::Away, {EStyleMove::Curl});
		TestEqual("Away has one", Chain.ValueFor(EFootballTeam::Away), 1);
		TestEqual("Home has none", Chain.ValueFor(EFootballTeam::Home), 0);
	});

	It("expires when nobody touches the ball", [this]()
	{
		FStyleChain Chain;
		Chain.AddTouch(EFootballTeam::Home, {EStyleMove::Flick});
		TestFalse("not yet", Chain.Tick(Tuning.ChainTimeout * 0.5, Tuning));
		TestTrue("expired", Chain.Tick(Tuning.ChainTimeout, Tuning));
		TestEqual("empty", Chain.Value(), 0);
	});

	It("makes a Golazo from three different moves, for the team that played them", [this]()
	{
		FStyleChain Chain;
		Chain.AddTouch(EFootballTeam::Home, {EStyleMove::Flick});
		Chain.AddTouch(EFootballTeam::Home, {EStyleMove::Volley});
		TestFalse("two is not enough", Chain.IsGolazo(EFootballTeam::Home, Tuning));
		Chain.AddTouch(EFootballTeam::Home, {EStyleMove::Curl});
		TestTrue("three is", Chain.IsGolazo(EFootballTeam::Home, Tuning));
		TestFalse("not for the other team", Chain.IsGolazo(EFootballTeam::Away, Tuning));
	});
}

BEGIN_DEFINE_SPEC(FMatchRulesSpec, "JustFootball.MatchRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
	FMatchTuning Tuning;

	FMatchRules InPlay() const
	{
		FMatchRules Rules;
		Rules.Start(EFootballTeam::Home);
		Rules.Tick(Tuning.KickoffDelay + 0.1, Tuning);
		return Rules;
	}
END_DEFINE_SPEC(FMatchRulesSpec)

void FMatchRulesSpec::Define()
{
	It("starts at nil-nil and goes live after the kickoff delay", [this]()
	{
		FMatchRules Rules;
		Rules.Start(EFootballTeam::Home);
		TestTrue("kickoff", Rules.GetPhase() == EMatchPhase::Kickoff);
		TestFalse("not yet", Rules.Tick(0.1, Tuning));
		TestTrue("changed", Rules.Tick(Tuning.KickoffDelay, Tuning));
		TestTrue("playing", Rules.GetPhase() == EMatchPhase::Playing);
		TestEqual("home", Rules.GetScore(EFootballTeam::Home), 0);
		TestEqual("away", Rules.GetScore(EFootballTeam::Away), 0);
	});

	It("gives one point for a goal and two for a Golazo", [this]()
	{
		FMatchRules Plain = InPlay();
		TestEqual("goal", Plain.ScoreGoal(EFootballTeam::Home, false, Tuning), 1);
		FMatchRules Stylish = InPlay();
		TestEqual("golazo", Stylish.ScoreGoal(EFootballTeam::Home, true, Tuning), 2);
		TestEqual("score", Stylish.GetScore(EFootballTeam::Home), 2);
	});

	It("ignores goals while the ball is dead", [this]()
	{
		FMatchRules Rules = InPlay();
		Rules.ScoreGoal(EFootballTeam::Home, false, Tuning);
		TestEqual("second one ignored", Rules.ScoreGoal(EFootballTeam::Home, false, Tuning), 0);
		TestEqual("score", Rules.GetScore(EFootballTeam::Home), 1);
	});

	It("gives the next kickoff to the team that conceded", [this]()
	{
		FMatchRules Rules = InPlay();
		Rules.ScoreGoal(EFootballTeam::Home, false, Tuning);
		TestTrue("changed", Rules.Tick(Tuning.CelebrationTime + 0.1, Tuning));
		TestTrue("kickoff", Rules.GetPhase() == EMatchPhase::Kickoff);
		TestTrue("away kicks off", Rules.GetKickoffTeam() == EFootballTeam::Away);
	});

	It("finishes when a team reaches the target", [this]()
	{
		FMatchRules Rules = InPlay();
		for (int32 Goal = 0; Goal < Tuning.PointsToWin; ++Goal)
		{
			TestTrue("no winner yet", !Rules.GetWinner(Tuning).IsSet());
			Rules.ScoreGoal(EFootballTeam::Away, false, Tuning);
			Rules.Tick(Tuning.CelebrationTime + 0.1, Tuning);
			Rules.Tick(Tuning.KickoffDelay + 0.1, Tuning);
		}
		TestTrue("finished", Rules.GetPhase() == EMatchPhase::Finished);
		TestTrue("away won", Rules.GetWinner(Tuning).Get(EFootballTeam::Home) == EFootballTeam::Away);
	});

	It("can start a rematch from nil-nil", [this]()
	{
		FMatchRules Rules = InPlay();
		Rules.ScoreGoal(EFootballTeam::Home, true, Tuning);
		Rules.Start(EFootballTeam::Away);
		TestEqual("score reset", Rules.GetScore(EFootballTeam::Home), 0);
		TestTrue("kickoff", Rules.GetPhase() == EMatchPhase::Kickoff);
	});
}

#endif
