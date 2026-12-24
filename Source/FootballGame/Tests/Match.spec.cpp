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

	void ScoreAndRestart(FMatchRules& Rules, EFootballTeam Team) const
	{
		Rules.ScoreGoal(Team);
		Rules.Tick(Tuning.CelebrationTime + 0.1, Tuning);
		Rules.Tick(Tuning.KickoffDelay + 0.1, Tuning);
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

	It("counts every goal once", [this]()
	{
		FMatchRules Rules = InPlay();
		TestTrue("goal", Rules.ScoreGoal(EFootballTeam::Home));
		TestEqual("score", Rules.GetScore(EFootballTeam::Home), 1);
	});

	It("ignores goals while the ball is dead", [this]()
	{
		FMatchRules Rules = InPlay();
		Rules.ScoreGoal(EFootballTeam::Home);
		TestFalse("second one ignored", Rules.ScoreGoal(EFootballTeam::Home));
		TestEqual("score", Rules.GetScore(EFootballTeam::Home), 1);
	});

	It("gives the next kickoff to the team that conceded", [this]()
	{
		FMatchRules Rules = InPlay();
		Rules.ScoreGoal(EFootballTeam::Home);
		TestTrue("changed", Rules.Tick(Tuning.CelebrationTime + 0.1, Tuning));
		TestTrue("kickoff", Rules.GetPhase() == EMatchPhase::Kickoff);
		TestTrue("away kicks off", Rules.GetKickoffTeam() == EFootballTeam::Away);
	});

	It("is best of three: two goals win it", [this]()
	{
		FMatchRules Rules = InPlay();
		ScoreAndRestart(Rules, EFootballTeam::Away);
		TestTrue("one is not enough", Rules.GetPhase() == EMatchPhase::Playing);
		ScoreAndRestart(Rules, EFootballTeam::Away);
		TestTrue("finished", Rules.GetPhase() == EMatchPhase::Finished);
		TestTrue("away won", Rules.GetWinner(Tuning).Get(EFootballTeam::Home) == EFootballTeam::Away);
	});

	It("goes to a decider at one-all", [this]()
	{
		FMatchRules Rules = InPlay();
		ScoreAndRestart(Rules, EFootballTeam::Away);
		ScoreAndRestart(Rules, EFootballTeam::Home);
		TestTrue("still playing", Rules.GetPhase() == EMatchPhase::Playing);
		TestFalse("no winner", Rules.GetWinner(Tuning).IsSet());
		ScoreAndRestart(Rules, EFootballTeam::Home);
		TestTrue("home won", Rules.GetWinner(Tuning).Get(EFootballTeam::Away) == EFootballTeam::Home);
	});

	It("can start a rematch from nil-nil", [this]()
	{
		FMatchRules Rules = InPlay();
		Rules.ScoreGoal(EFootballTeam::Home);
		Rules.Start(EFootballTeam::Away);
		TestEqual("score reset", Rules.GetScore(EFootballTeam::Home), 0);
		TestTrue("kickoff", Rules.GetPhase() == EMatchPhase::Kickoff);
	});
}

#endif
